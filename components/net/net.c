// CCXBot · WiFi: estación, reintentos y modo de configuración (REQ-SIS-16..20)
// Diseño inspirado en esp32-s3-weather (MIT), docs/ARCHITECTURE.md «Wi-Fi setup / captive portal»: los reintentos
// se pausan mientras la red de configuración está activa, porque cambian de canal y el móvil no logra unirse.
#include "net.h"

#include <string.h>
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "dns_server.h"  // necesita esp_netif.h antes
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "net_priv.h"
#include "nvs.h"

#define NS                   "net"
#define K_SSID               "ssid"
#define K_PASS               "pass"
#define K_AP_PASS            "ap_pass"
#define SETUP_IDLE_TIMEOUT_US (10LL * 60 * 1000000)  // REQ-SIS-17: 10 minutos sin actividad
#define AP_IP                "192.168.4.1"

static const char *TAG = "net";

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static net_status_t s_st;
static char s_pass[NET_PASS_MAX + 1];  // nunca se escribe en el log (REQ-SIS-19)
static bool s_have_creds;
static bool s_paused;                  // reintentos pausados por el modo de configuración (REQ-SIS-17)
static int s_attempt;
static int64_t s_first_fail_us;
static esp_timer_handle_t s_retry_timer;
static esp_timer_handle_t s_idle_timer;
static esp_timer_handle_t s_restart_timer;
static esp_netif_t *s_ap_netif;
static bool s_dns_started;

// --- Credenciales en NVS ---

static void load_creds(void)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    size_t len = sizeof(s_st.ssid);
    char ssid[NET_SSID_MAX + 1] = "";
    if (nvs_get_str(h, K_SSID, ssid, &len) == ESP_OK && net_ssid_valid(ssid)) {
        len = sizeof(s_pass);
        if (nvs_get_str(h, K_PASS, s_pass, &len) != ESP_OK) {
            s_pass[0] = '\0';
        }
        strcpy(s_st.ssid, ssid);
        s_have_creds = net_pass_valid(s_pass);
    }
    len = sizeof(s_st.ap_pass);
    if (nvs_get_str(h, K_AP_PASS, s_st.ap_pass, &len) != ESP_OK || strlen(s_st.ap_pass) != NET_AP_PASS_LEN) {
        // REQ-SIS-16: contraseña propia del dispositivo, generada en el primer arranque.
        uint8_t rnd[NET_AP_PASS_LEN];
        esp_fill_random(rnd, sizeof(rnd));
        net_make_ap_pass(s_st.ap_pass, rnd);
        nvs_set_str(h, K_AP_PASS, s_st.ap_pass);
        nvs_commit(h);
        ESP_LOGI(TAG, "setup network password generated");
    }
    nvs_close(h);
}

esp_err_t net_save_credentials(const char *ssid, const char *pass)
{
    if (!net_ssid_valid(ssid) || !net_pass_valid(pass)) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_str(h, K_SSID, ssid);
        if (err == ESP_OK) {
            err = nvs_set_str(h, K_PASS, pass);
        }
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    }
    ESP_LOGI(TAG, "credentials for '%s' %s", ssid, err == ESP_OK ? "saved" : "NOT saved");
    return err;
}

void net_restart_soon(void)
{
    // Deja tiempo a la respuesta HTTP antes de reiniciar (REQ-SIS-16).
    esp_timer_start_once(s_restart_timer, 1500 * 1000);
}

void net_setup_activity(void)
{
    portENTER_CRITICAL(&s_lock);
    bool idle_timeout = s_st.setup_active && !s_st.setup_first_time;
    portEXIT_CRITICAL(&s_lock);
    if (idle_timeout) {
        esp_timer_stop(s_idle_timer);
        esp_timer_start_once(s_idle_timer, SETUP_IDLE_TIMEOUT_US);
    }
}

// --- Estación y reintentos (REQ-SIS-18) ---

static void apply_sta_config(void)
{
    wifi_config_t cfg = {0};
    net_put_field(cfg.sta.ssid, sizeof(cfg.sta.ssid), s_st.ssid);
    net_put_field(cfg.sta.password, sizeof(cfg.sta.password), s_pass);
    cfg.sta.threshold.authmode = s_pass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    cfg.sta.pmf_cfg.capable = true;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
}

static void connect_now(void)
{
    portENTER_CRITICAL(&s_lock);
    s_st.state = NET_STATE_CONNECTING;
    portEXIT_CRITICAL(&s_lock);
    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "connect: %s", esp_err_to_name(err));
    }
}

static void retry_cb(void *arg)
{
    if (!s_paused && s_have_creds) {
        connect_now();
    }
}

static void schedule_retry(void)
{
    int64_t now = esp_timer_get_time();
    if (s_attempt == 0) {
        s_first_fail_us = now;
    }
    s_attempt++;
    uint32_t delay = net_backoff_ms(s_attempt, (uint32_t)((now - s_first_fail_us) / 1000));
    ESP_LOGI(TAG, "retry #%d in %lu ms", s_attempt, (unsigned long)delay);
    esp_timer_stop(s_retry_timer);
    esp_timer_start_once(s_retry_timer, (uint64_t)delay * 1000);
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_have_creds && !s_paused) {
            connect_now();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        bool was_connected;
        portENTER_CRITICAL(&s_lock);
        was_connected = s_st.state == NET_STATE_CONNECTED;
        s_st.state = s_have_creds ? NET_STATE_CONNECTING : NET_STATE_NO_CONFIG;
        s_st.ip[0] = '\0';
        s_st.rssi = 0;
        portEXIT_CRITICAL(&s_lock);
        ESP_LOGI(TAG, "disconnected (reason %d)%s", d->reason, was_connected ? ", connection lost" : "");
        if (s_have_creds && !s_paused) {
            schedule_retry();
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        portENTER_CRITICAL(&s_lock);
        s_st.state = NET_STATE_CONNECTED;
        esp_ip4addr_ntoa(&e->ip_info.ip, s_st.ip, sizeof(s_st.ip));
        portEXIT_CRITICAL(&s_lock);
        s_attempt = 0;
        ESP_LOGI(TAG, "connected to '%s', ip %s", s_st.ssid, s_st.ip);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED) {
        ESP_LOGI(TAG, "a device joined the setup network");
        net_setup_activity();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        net_portal_scan_done();
    }
}

// --- Modo de configuración (REQ-SIS-16, REQ-SIS-17) ---

static void idle_cb(void *arg)
{
    ESP_LOGI(TAG, "setup idle for 10 min, closing it");
    net_setup_stop();
}

static void restart_cb(void *arg)
{
    ESP_LOGI(TAG, "restarting to apply the new network");
    esp_restart();
}

static void set_captive_dhcp_option(void)
{
    // DHCP opción 114 (RFC 8910): el móvil abre el portal por sí solo.
    static char uri[] = "http://" AP_IP "/";
    esp_netif_dhcps_stop(s_ap_netif);
    esp_netif_dhcps_option(s_ap_netif, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, uri, strlen(uri));
    esp_netif_dhcps_start(s_ap_netif);
}

esp_err_t net_setup_start(void)
{
    portENTER_CRITICAL(&s_lock);
    bool active = s_st.setup_active;
    portEXIT_CRITICAL(&s_lock);
    if (active) {
        return ESP_OK;
    }
    // REQ-SIS-17: se pausan los reintentos y se cancela un intento en curso (si ya hay conexión, se mantiene).
    s_paused = true;
    esp_timer_stop(s_retry_timer);
    net_status_t st;
    net_status(&st);
    if (st.state == NET_STATE_CONNECTING) {
        esp_wifi_disconnect();
    }

    wifi_config_t ap = {0};
    size_t n = net_put_field(ap.ap.ssid, sizeof(ap.ap.ssid), st.ap_ssid);
    ap.ap.ssid_len = (uint8_t)n;
    net_put_field(ap.ap.password, sizeof(ap.ap.password), st.ap_pass);
    ap.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
    ap.ap.pmf_cfg.capable = true;
    ap.ap.max_connection = 2;
    ap.ap.channel = 1;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    set_captive_dhcp_option();
    if (!s_dns_started) {
        // Se arranca una vez y no se para nunca: stop_dns_server() no cierra el socket y el puerto 53 queda
        // ocupado para la siguiente vez (lección de weather).
        dns_server_config_t cfg = DNS_SERVER_CONFIG_SINGLE("*", "WIFI_AP_DEF");
        start_dns_server(&cfg);
        s_dns_started = true;
    }
    esp_err_t err = net_portal_start();

    portENTER_CRITICAL(&s_lock);
    s_st.setup_active = true;
    s_st.setup_first_time = !s_have_creds;
    portEXIT_CRITICAL(&s_lock);
    net_setup_activity();
    net_portal_scan(true);
    ESP_LOGI(TAG, "setup network '%s' up (portal %s)", st.ap_ssid, err == ESP_OK ? "ok" : "FAILED");
    return err;
}

void net_setup_stop(void)
{
    portENTER_CRITICAL(&s_lock);
    bool active = s_st.setup_active;
    s_st.setup_active = false;
    s_st.setup_first_time = false;
    portEXIT_CRITICAL(&s_lock);
    if (!active) {
        return;
    }
    esp_timer_stop(s_idle_timer);
    net_portal_stop();
    esp_wifi_set_mode(WIFI_MODE_STA);
    s_paused = false;
    ESP_LOGI(TAG, "setup network down");
    net_status_t st;
    net_status(&st);
    if (s_have_creds && st.state != NET_STATE_CONNECTED) {
        s_attempt = 0;
        esp_timer_start_once(s_retry_timer, 1000 * 1000);
    }
}

// --- API ---

void net_status(net_status_t *out)
{
    portENTER_CRITICAL(&s_lock);
    *out = s_st;
    portEXIT_CRITICAL(&s_lock);
    if (out->state == NET_STATE_CONNECTED) {
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            out->rssi = ap.rssi;
        }
    }
}

esp_err_t net_init(void)
{
    load_creds();
    s_st.state = s_have_creds ? NET_STATE_CONNECTING : NET_STATE_NO_CONFIG;

    ESP_ERROR_CHECK(esp_netif_init());
    esp_netif_create_default_wifi_sta();
    s_ap_netif = esp_netif_create_default_wifi_ap();

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(s_st.ap_ssid, sizeof(s_st.ap_ssid), "CCXBot-%02X%02X", mac[4], mac[5]);  // REQ-SIS-01, REQ-SIS-16

    const esp_timer_create_args_t retry = {.callback = retry_cb, .name = "net_retry"};
    const esp_timer_create_args_t idle = {.callback = idle_cb, .name = "net_idle"};
    const esp_timer_create_args_t restart = {.callback = restart_cb, .name = "net_restart"};
    ESP_ERROR_CHECK(esp_timer_create(&retry, &s_retry_timer));
    ESP_ERROR_CHECK(esp_timer_create(&idle, &s_idle_timer));
    ESP_ERROR_CHECK(esp_timer_create(&restart, &s_restart_timer));

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    // Las credenciales las guarda este módulo en su espacio de NVS; el driver no guarda copia propia.
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    if (s_have_creds) {
        apply_sta_config();
    }
    ESP_ERROR_CHECK(esp_wifi_start());

    if (s_have_creds) {
        ESP_LOGI(TAG, "saved network '%s', connecting in background", s_st.ssid);
        return ESP_OK;
    }
    ESP_LOGI(TAG, "no saved network: opening setup");
    return net_setup_start();
}
