// CCXBot · clima: configuración, caché, descargas HTTPS y avisos (REQ-CLI-01..07, REQ-CLI-11, REQ-CLI-12)
#include "weather.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "alerts_logic.h"
#include "cJSON.h"
#include "clock.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "net.h"
#include "notify.h"
#include "nvs.h"
#include "settings.h"

static const char *TAG = "weather";

#define NVS_NS        "weather"
#define NVS_KEY_CFG   "cfg"
#define CFG_VERSION   1
#define FORECAST_MAX  (256 * 1024)   // el JSON ronda los 40 KB; margen para 10 días
#define ALERTS_BUF    (24 * 1024)    // una entrada del feed ocupa ~2 KB
#define READ_CHUNK    4096
#define TASK_STACK    6144           // TLS y esp_http_client (usa ~4,3 KB, medido); interna: la tarea escribe en FAT
#define WAKE_MS       30000
#define FETCH_NOW_MIN_S 60

typedef struct {
    uint8_t version;
    weather_config_t cfg;
} cfg_blob_t;

typedef struct {
    wx_forecast_t f;
    int64_t expires;
    char last_modified[40];
} cache_file_t;

static SemaphoreHandle_t s_mux;
static TaskHandle_t s_task;
static const char *s_cache_path;
static weather_config_t s_cfg;
static wx_forecast_t s_fc;
static bool s_has_fc;
static weather_status_t s_st;
static int64_t s_expires;
static char s_last_modified[40];
static int64_t s_last_attempt;
static volatile uint32_t s_version;
static int s_alert_failures;

static void lock(void) { xSemaphoreTake(s_mux, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(s_mux); }
static void changed(void) { s_version++; }

// cJSON reserva en PSRAM (REQ-CLI-05): el árbol del pronóstico pasa de 100 KB.
static void *psram_malloc(size_t n)
{
    return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

// --- configuración ---

static const char *effective_country(const weather_config_t *c)
{
    if (c->country[0]) {
        return c->country;
    }
    settings_t s = settings_get();
    const char *k = wx_country_from_tz(s.tz_name);
    return k ? k : "";
}

static esp_err_t save_cfg(void)
{
    cfg_blob_t b = {.version = CFG_VERSION};
    lock();
    b.cfg = s_cfg;
    unlock();
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_blob(h, NVS_KEY_CFG, &b, sizeof(b));
        if (err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save config failed: %s", esp_err_to_name(err));
    }
    return err;
}

static void load_cfg(void)
{
    memset(&s_cfg, 0, sizeof(s_cfg));
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) {
        return;
    }
    cfg_blob_t b;
    size_t len = sizeof(b);
    if (nvs_get_blob(h, NVS_KEY_CFG, &b, &len) == ESP_OK && len == sizeof(b) && b.version == CFG_VERSION) {
        s_cfg = b.cfg;
        s_cfg.name[WEATHER_NAME_MAX - 1] = 0;
        s_cfg.country[WEATHER_COUNTRY_MAX - 1] = 0;
        s_cfg.zone[WEATHER_ZONE_MAX - 1] = 0;
        if (s_cfg.has_location && !wx_location_valid(s_cfg.lat, s_cfg.lon)) {
            s_cfg.has_location = false;
        }
    }
    nvs_close(h);
}

// --- caché (REQ-CLI-06) ---

static void cache_load(void)
{
    FILE *f = fopen(s_cache_path, "rb");
    if (!f) {
        return;
    }
    cache_file_t *c = heap_caps_malloc(sizeof(*c), MALLOC_CAP_SPIRAM);
    if (c && fread(c, 1, sizeof(*c), f) == sizeof(*c) && s_cfg.has_location &&
        wx_cache_valid(&c->f, s_cfg.lat, s_cfg.lon)) {
        s_fc = c->f;
        s_has_fc = true;
        s_expires = c->expires;
        c->last_modified[sizeof(c->last_modified) - 1] = 0;
        strcpy(s_last_modified, c->last_modified);
        ESP_LOGI(TAG, "cache loaded: fetched %lld, %d hours, %d days", (long long)s_fc.fetched, s_fc.n_hours,
                 s_fc.n_days);
    } else {
        ESP_LOGW(TAG, "cache ignored (other location or format)");
    }
    free(c);
    fclose(f);
}

static void cache_save(void)
{
    cache_file_t *c = heap_caps_calloc(1, sizeof(*c), MALLOC_CAP_SPIRAM);
    if (!c) return;
    lock();
    c->f = s_fc;
    c->expires = s_expires;
    strcpy(c->last_modified, s_last_modified);
    unlock();
    FILE *f = fopen(s_cache_path, "wb");
    if (f) {
        size_t n = fwrite(c, 1, sizeof(*c), f);
        fclose(f);
        if (n != sizeof(*c)) ESP_LOGW(TAG, "cache write short");
    } else {
        ESP_LOGW(TAG, "cache open failed");
    }
    free(c);
}

// --- HTTP ---

typedef struct {
    char expires[40];
    char last_modified[40];
} http_hdrs_t;

static esp_err_t http_event(esp_http_client_event_t *e)
{
    if (e->event_id == HTTP_EVENT_ON_HEADER && e->user_data) {
        http_hdrs_t *h = e->user_data;
        if (!strcasecmp(e->header_key, "Expires")) {
            snprintf(h->expires, sizeof(h->expires), "%s", e->header_value);
        } else if (!strcasecmp(e->header_key, "Last-Modified")) {
            snprintf(h->last_modified, sizeof(h->last_modified), "%s", e->header_value);
        }
    }
    return ESP_OK;
}

typedef bool (*sink_fn)(void *ctx, const char *data, size_t len);

// GET con TLS verificado (REQ-CLI-03). Devuelve el código HTTP o 0 si falla la red; el cuerpo de un 200 va a sink.
static int http_get(const char *url, const char *if_modified_since, http_hdrs_t *hdrs, sink_fn sink, void *ctx,
                    size_t *body_len)
{
    static char ua[80];  // «CCXBot/» + versión (hasta 32) + URL del repo
    if (!ua[0]) {
        snprintf(ua, sizeof(ua), "CCXBot/%s github.com/CCATRIX/CCXBot", esp_app_get_description()->version);
    }
    const esp_http_client_config_t cfg = {
        .url = url,
        .user_agent = ua,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .buffer_size = 2048,
        .buffer_size_tx = 1024,
        .event_handler = http_event,
        .user_data = hdrs,
    };
    *body_len = 0;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return 0;
    if (if_modified_since && *if_modified_since) {
        esp_http_client_set_header(c, "If-Modified-Since", if_modified_since);
    }
    int status = 0;
    char *chunk = NULL;
    esp_err_t err = esp_http_client_open(c, 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "open %s: %s", url, esp_err_to_name(err));
        goto out;
    }
    if (esp_http_client_fetch_headers(c) < 0) {
        ESP_LOGW(TAG, "headers failed");
        goto out;
    }
    status = esp_http_client_get_status_code(c);
    if (status != 200) {
        goto out;
    }
    chunk = heap_caps_malloc(READ_CHUNK, MALLOC_CAP_SPIRAM);
    if (!chunk) {
        status = 0;
        goto out;
    }
    for (;;) {
        int n = esp_http_client_read(c, chunk, READ_CHUNK);
        if (n < 0) {
            ESP_LOGW(TAG, "read error");
            status = 0;
            break;
        }
        if (n == 0) {
            if (!esp_http_client_is_complete_data_received(c)) {
                ESP_LOGW(TAG, "body incomplete");
                status = 0;
            }
            break;
        }
        *body_len += (size_t)n;
        if (!sink(ctx, chunk, (size_t)n)) {
            status = 0;
            break;
        }
    }
out:
    free(chunk);
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
    return status;
}

typedef struct {
    char *buf;
    size_t len, cap;
} grow_buf_t;

static bool sink_grow(void *ctx, const char *data, size_t len)
{
    grow_buf_t *g = ctx;
    if (g->len + len + 1 > g->cap) {
        size_t cap = g->cap ? g->cap * 2 : 64 * 1024;
        while (cap < g->len + len + 1) cap *= 2;
        if (cap > FORECAST_MAX) {
            ESP_LOGW(TAG, "forecast too large");
            return false;
        }
        char *nb = heap_caps_realloc(g->buf, cap, MALLOC_CAP_SPIRAM);
        if (!nb) return false;
        g->buf = nb;
        g->cap = cap;
    }
    memcpy(g->buf + g->len, data, len);
    g->len += len;
    g->buf[g->len] = 0;
    return true;
}

static void log_mem(const char *what, int status, size_t bytes, int64_t t0)
{
    ESP_LOGI(TAG, "%s: HTTP %d, %u B in %lld ms | internal=%u min=%u", what, status, (unsigned)bytes,
             (long long)((esp_timer_get_time() - t0) / 1000), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
}

// --- pronóstico (REQ-CLI-03..06) ---

static void fetch_forecast(float lat, float lon)
{
    char url[128];
    snprintf(url, sizeof(url), "https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=%.4f&lon=%.4f",
             (double)wx_round4(lat), (double)wx_round4(lon));
    char ims[40];
    lock();
    // If-Modified-Since solo si el dato guardado es de esta ubicación
    snprintf(ims, sizeof(ims), "%s", s_has_fc ? s_last_modified : "");
    s_st.state = WEATHER_FETCHING;
    changed();
    unlock();

    http_hdrs_t hdrs = {0};
    grow_buf_t body = {0};
    size_t n;
    int64_t t0 = esp_timer_get_time();
    int status = http_get(url, ims, &hdrs, sink_grow, &body, &n);
    log_mem("forecast", status, n, t0);
    int64_t now = (int64_t)time(NULL);
    int64_t expires = wx_parse_http_date(hdrs.expires);

    bool ok = false, store = false;
    if (status == 200 && body.buf) {
        wx_forecast_t *f = heap_caps_malloc(sizeof(*f), MALLOC_CAP_SPIRAM);
        if (f && wx_parse_met(body.buf, body.len, now, f)) {
            // MET devuelve las coordenadas redondeadas: se guarda la ubicación pedida para la caché
            f->lat = lat;
            f->lon = lon;
            lock();
            s_fc = *f;
            s_has_fc = true;
            snprintf(s_last_modified, sizeof(s_last_modified), "%s", hdrs.last_modified);
            unlock();
            ok = store = true;
            ESP_LOGI(TAG, "now %.1f C %s, %d hours, %d days", (double)f->temp, f->desc, f->n_hours, f->n_days);
        } else {
            ESP_LOGW(TAG, "forecast parse failed");
        }
        free(f);
    } else if (status == 304) {
        ok = true;  // sin cambios: el dato guardado sigue valiendo
        lock();
        s_fc.fetched = now;
        unlock();
        store = true;
    }
    free(body.buf);

    lock();
    s_st.last_http = status;
    s_st.failures = ok ? 0 : s_st.failures + 1;
    s_expires = ok ? expires : s_expires;
    s_st.next_fetch = wx_next_fetch(now, ok, expires, s_st.failures);
    s_st.state = ok ? WEATHER_OK : WEATHER_ERROR;
    changed();
    unlock();
    if (store) {
        cache_save();
    }
    ESP_LOGI(TAG, "next forecast in %lld s", (long long)(s_st.next_fetch - now));
}

// --- avisos (REQ-CLI-07) ---

static bool sink_alerts(void *ctx, const char *data, size_t len)
{
    wx_alerts_feed(ctx, data, len);
    return true;
}

static void post_alert(const wx_alert_t *a)
{
    char from[24], to[24], detail[160];
    time_t t1 = (time_t)a->onset, t2 = (time_t)a->expires;
    struct tm lt;
    localtime_r(&t1, &lt);
    strftime(from, sizeof(from), "%a %H:%M", &lt);
    localtime_r(&t2, &lt);
    strftime(to, sizeof(to), "%a %H:%M", &lt);
    snprintf(detail, sizeof(detail), "%s\n%s - %s\nMeteoalarm", a->area, a->onset > 0 ? from : "now",
             a->expires > 0 ? to : "?");
    int p = wx_alert_prio(a->severity);
    notify_result_t r = notify_post("weather", a->id, (notify_prio_t)p, a->title, detail, a->expires);
    ESP_LOGI(TAG, "alert %s [%s] %s -> notify %d", a->code, a->severity, a->title, (int)r);
}

static void fetch_alerts(const char *country, const char *zone)
{
    char url[128];
    snprintf(url, sizeof(url), "https://feeds.meteoalarm.org/feeds/meteoalarm-legacy-atom-%s", country);
    wx_alerts_parser_t *p = heap_caps_malloc(sizeof(*p), MALLOC_CAP_SPIRAM);
    char *buf = heap_caps_malloc(ALERTS_BUF, MALLOC_CAP_SPIRAM);
    int64_t now = (int64_t)time(NULL);
    int status = 0;
    size_t n = 0;
    if (p && buf) {
        wx_alerts_begin(p, buf, ALERTS_BUF, zone, now);
        http_hdrs_t hdrs = {0};
        int64_t t0 = esp_timer_get_time();
        status = http_get(url, NULL, &hdrs, sink_alerts, p, &n);
        log_mem("alerts", status, n, t0);
    }
    bool ok = status == 200;
    if (ok) {
        ESP_LOGI(TAG, "alerts: %d entries, %d for '%s'", p->entries, p->n, zone);
        for (int i = 0; i < p->n; i++) {
            post_alert(&p->alerts[i]);
        }
    }
    lock();
    s_alert_failures = ok ? 0 : s_alert_failures + 1;
    if (ok) {
        s_st.alerts = ALERTS_OK;
        s_st.alerts_active = p->n;
    } else {
        s_st.alerts = ALERTS_ERROR;
    }
    s_st.next_alerts = ok ? now + WX_ALERTS_INTERVAL_S : wx_next_fetch(now, false, 0, s_alert_failures);
    changed();
    unlock();
    free(buf);
    free(p);
}

// --- tarea ---

static void weather_task(void *arg)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(WAKE_MS));
        lock();
        weather_config_t cfg = s_cfg;
        unlock();
        net_status_t ns;
        net_status(&ns);
        bool online = ns.state == NET_STATE_CONNECTED && clock_valid();
        int64_t now = (int64_t)time(NULL);
        const char *country = effective_country(&cfg);

        lock();
        snprintf(s_st.country, sizeof(s_st.country), "%s", country);
        alerts_state_t as = !cfg.zone[0] ? ALERTS_NO_ZONE : !country[0] ? ALERTS_NO_SERVICE : s_st.alerts;
        if (as == ALERTS_NO_ZONE || as == ALERTS_NO_SERVICE) {
            s_st.alerts_active = 0;
        } else if (s_st.alerts == ALERTS_NO_ZONE || s_st.alerts == ALERTS_NO_SERVICE) {
            as = ALERTS_PENDING;
        }
        if (as != s_st.alerts) {
            s_st.alerts = as;
            changed();
        }
        weather_state_t ws = s_st.state;
        if (!cfg.has_location) {
            ws = WEATHER_NO_LOCATION;
        } else if (!online && ws != WEATHER_ERROR) {
            ws = WEATHER_WAITING;
        } else if (online && ws == WEATHER_WAITING && s_has_fc && now < s_st.next_fetch) {
            ws = WEATHER_OK;  // la caché sigue vigente (Expires): no hace falta pedir nada
        }
        if (ws != s_st.state) {
            s_st.state = ws;
            changed();
        }
        bool want_fc = cfg.has_location && online && now >= s_st.next_fetch;
        bool want_al = cfg.zone[0] && country[0] && online && now >= s_st.next_alerts;
        unlock();

        // Una sola descarga TLS a la vez (REQ-CLI-05): esta tarea es la única que descarga
        if (want_fc) {
            s_last_attempt = now;
            fetch_forecast(cfg.lat, cfg.lon);
        }
        if (want_al) {
            fetch_alerts(country, cfg.zone);
        }
    }
}

// --- API ---

esp_err_t weather_init(const char *cache_path)
{
    s_mux = xSemaphoreCreateMutex();
    s_cache_path = cache_path;
    cJSON_Hooks hooks = {.malloc_fn = psram_malloc, .free_fn = free};
    cJSON_InitHooks(&hooks);
    load_cfg();
    cache_load();
    s_st.state = s_cfg.has_location ? WEATHER_WAITING : WEATHER_NO_LOCATION;
    s_st.alerts = s_cfg.zone[0] ? ALERTS_PENDING : ALERTS_NO_ZONE;
    int64_t now = (int64_t)time(NULL);
    // Respeta el Expires guardado (REQ-CLI-03) si la hora ya es válida; si no, se decide al tener hora
    s_st.next_fetch = (s_has_fc && clock_valid() && s_expires > now) ? s_expires : 0;
    ESP_LOGI(TAG, "location=%s alerts=%s/%s", s_cfg.has_location ? (s_cfg.name[0] ? s_cfg.name : "set") : "none",
             s_cfg.country[0] ? s_cfg.country : "auto", s_cfg.zone[0] ? s_cfg.zone : "-");
    if (xTaskCreate(weather_task, "weather", TASK_STACK, NULL, 3, &s_task) != pdPASS) {
        ESP_LOGE(TAG, "task create failed");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

uint32_t weather_version(void)
{
    return s_version;
}

bool weather_get(wx_forecast_t *out)
{
    if (!s_mux) return false;
    lock();
    bool ok = s_has_fc;
    if (ok) *out = s_fc;
    unlock();
    return ok;
}

void weather_status(weather_status_t *out)
{
    if (!s_mux) {
        memset(out, 0, sizeof(*out));
        return;
    }
    lock();
    *out = s_st;
    out->has_data = s_has_fc;
    out->stale = s_has_fc && ((int64_t)time(NULL) - s_fc.fetched > WX_STALE_S || !clock_valid());
    unlock();
}

weather_config_t weather_config(void)
{
    weather_config_t c = {0};
    if (!s_mux) return c;
    lock();
    c = s_cfg;
    unlock();
    return c;
}

static void kick(void)
{
    if (s_task) xTaskNotifyGive(s_task);
}

esp_err_t weather_set_location(float lat, float lon, const char *name)
{
    if (!wx_location_valid(lat, lon)) {
        return ESP_ERR_INVALID_ARG;
    }
    lat = wx_round4(lat);
    lon = wx_round4(lon);
    lock();
    bool moved = !s_cfg.has_location || fabsf(s_cfg.lat - lat) > 0.0001f || fabsf(s_cfg.lon - lon) > 0.0001f;
    s_cfg.has_location = true;
    s_cfg.lat = lat;
    s_cfg.lon = lon;
    snprintf(s_cfg.name, sizeof(s_cfg.name), "%s", name ? name : "");
    if (moved) {
        // REQ-CLI-06: el dato de otra ubicación se descarta
        s_has_fc = false;
        s_last_modified[0] = 0;
        s_expires = 0;
        s_st.next_fetch = 0;
        s_st.failures = 0;
    }
    s_st.state = WEATHER_WAITING;
    changed();
    unlock();
    if (moved) remove(s_cache_path);
    kick();
    return save_cfg();
}

esp_err_t weather_clear_location(void)
{
    lock();
    s_cfg.has_location = false;
    s_cfg.name[0] = 0;
    s_has_fc = false;
    s_st.state = WEATHER_NO_LOCATION;
    changed();
    unlock();
    remove(s_cache_path);
    return save_cfg();
}

esp_err_t weather_set_alerts(const char *country, const char *zone)
{
    bool auto_c = !country || !*country || !strcmp(country, "auto");
    if (!auto_c && !wx_country_valid(country)) {
        return ESP_ERR_INVALID_ARG;
    }
    if (zone && strlen(zone) >= WEATHER_ZONE_MAX) {
        return ESP_ERR_INVALID_SIZE;
    }
    lock();
    snprintf(s_cfg.country, sizeof(s_cfg.country), "%s", auto_c ? "" : country);
    snprintf(s_cfg.zone, sizeof(s_cfg.zone), "%s", zone ? zone : "");
    s_st.alerts = s_cfg.zone[0] ? ALERTS_PENDING : ALERTS_NO_ZONE;
    s_st.alerts_active = 0;
    s_st.next_alerts = 0;
    changed();
    unlock();
    kick();
    return save_cfg();
}

esp_err_t weather_fetch_now(void)
{
    int64_t now = (int64_t)time(NULL);
    if (s_last_attempt && now - s_last_attempt < FETCH_NOW_MIN_S) {
        return ESP_ERR_INVALID_STATE;
    }
    lock();
    s_st.next_fetch = 0;
    s_st.next_alerts = 0;
    unlock();
    kick();
    return ESP_OK;
}
