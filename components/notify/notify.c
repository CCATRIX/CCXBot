// CCXBot · centro de notificaciones con persistencia (REQ-SIS-28..33)
#include "notify.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define FILE_MAGIC          0x4E584343u  // "CCXN"
#define FILE_VERSION        1
#define SAVE_MIN_PERIOD_MS  10000        // REQ-SIS-29: como máximo una escritura cada 10 s
#define EXPIRE_PERIOD_MS    30000        // REQ-SIS-31
#define ALERT_QUEUE_LEN     8
#define VALID_TIME_MIN      1767225600   // 2026-01-01: por debajo, la hora del sistema no es válida

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t item_size;
    uint32_t count;
} file_hdr_t;

static const char *TAG = "notify";
static notify_store_t *s_st;  // en PSRAM (≈ 35 KB)
// Copia para guardar, también en PSRAM: como `static` ocupaba 35,6 KB de RAM interna para siempre (REQ-SIS-38)
static notify_item_t *s_save_buf;
static SemaphoreHandle_t s_mux;
static QueueHandle_t s_alerts;
static TaskHandle_t s_task;
static volatile uint32_t s_version;
static char s_path[48];

static int64_t now_s(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec >= VALID_TIME_MIN ? (int64_t)tv.tv_sec : 0;
}

static void changed(void)
{
    s_version++;
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}

static void load(void)
{
    FILE *f = fopen(s_path, "rb");
    if (!f) {
        ESP_LOGI(TAG, "no saved notifications");
        return;
    }
    file_hdr_t h;
    bool ok = fread(&h, sizeof(h), 1, f) == 1 && h.magic == FILE_MAGIC && h.version == FILE_VERSION &&
              h.item_size == sizeof(notify_item_t) && h.count <= NOTIFY_MAX;
    if (ok) {
        uint32_t max_seq = 0;
        for (uint32_t i = 0; i < h.count; i++) {
            notify_item_t *it = &s_st->items[i];
            if (fread(it, sizeof(*it), 1, f) != 1) {
                ok = false;
                break;
            }
            // Cadenas siempre terminadas aunque el fichero esté dañado.
            it->source[NOTIFY_SOURCE_MAX - 1] = it->ext_id[NOTIFY_EXT_ID_MAX - 1] = '\0';
            it->title[NOTIFY_TITLE_MAX - 1] = it->detail[NOTIFY_DETAIL_MAX - 1] = '\0';
            if (it->seq > max_seq) {
                max_seq = it->seq;
            }
        }
        s_st->next_seq = max_seq + 1;
    }
    fclose(f);
    if (!ok) {
        ESP_LOGW(TAG, "saved notifications unreadable, starting empty");
        notify_core_init(s_st);
    } else {
        ESP_LOGI(TAG, "%d notifications loaded (%d unread)", notify_core_count(s_st), notify_core_unread(s_st));
    }
}

static void save(void)
{
    // Se copia con el mutex tomado y se escribe sin él, para no bloquear la interfaz durante la escritura.
    notify_item_t *buf = s_save_buf;
    xSemaphoreTake(s_mux, portMAX_DELAY);
    uint32_t n = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        if (s_st->items[i].seq) {
            buf[n++] = s_st->items[i];
        }
    }
    xSemaphoreGive(s_mux);

    // Mismo nombre con extensión .tmp: la FAT de `storage` no tiene nombres largos (8.3) y «notify.bin.tmp» no era
    // válido, así que no se guardaba nada (2026-12-07).
    char tmp[56];
    snprintf(tmp, sizeof(tmp), "%s", s_path);
    char *dot = strrchr(tmp, '.');
    char *slash = strrchr(tmp, '/');
    if (dot && (!slash || dot > slash)) {
        *dot = '\0';
    }
    strlcat(tmp, ".tmp", sizeof(tmp));
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        ESP_LOGE(TAG, "cannot write %s", tmp);
        return;
    }
    file_hdr_t h = {.magic = FILE_MAGIC, .version = FILE_VERSION, .item_size = sizeof(notify_item_t), .count = n};
    bool ok = fwrite(&h, sizeof(h), 1, f) == 1 && (n == 0 || fwrite(buf, sizeof(buf[0]), n, f) == n);
    ok = (fclose(f) == 0) && ok;
    if (ok) {
        remove(s_path);
        ok = rename(tmp, s_path) == 0;
    }
    ESP_LOGI(TAG, "saved %lu notifications%s", (unsigned long)n, ok ? "" : " (FAILED)");
}

// REQ-SIS-29 y REQ-SIS-31: guarda los cambios agrupados y retira las caducadas.
static void notify_task(void *arg)
{
    int64_t last_save_ms = -SAVE_MIN_PERIOD_MS;
    bool dirty = false;
    for (;;) {
        TickType_t wait = pdMS_TO_TICKS(EXPIRE_PERIOD_MS);
        if (dirty) {
            int64_t left = last_save_ms + SAVE_MIN_PERIOD_MS - esp_timer_get_time() / 1000;
            wait = left > 0 ? pdMS_TO_TICKS(left) : 0;
        }
        if (ulTaskNotifyTake(pdTRUE, wait)) {
            dirty = true;
        }
        xSemaphoreTake(s_mux, portMAX_DELAY);
        int expired = notify_core_expire(s_st, now_s());
        xSemaphoreGive(s_mux);
        if (expired) {
            ESP_LOGI(TAG, "%d expired", expired);
            s_version++;
            dirty = true;
        }
        int64_t now_ms = esp_timer_get_time() / 1000;
        if (dirty && now_ms - last_save_ms >= SAVE_MIN_PERIOD_MS) {
            save();
            last_save_ms = now_ms;
            dirty = false;
        }
    }
}

esp_err_t notify_init(const char *path)
{
    snprintf(s_path, sizeof(s_path), "%s", path);
    s_st = heap_caps_calloc(1, sizeof(notify_store_t), MALLOC_CAP_SPIRAM);
    s_save_buf = heap_caps_calloc(NOTIFY_MAX, sizeof(notify_item_t), MALLOC_CAP_SPIRAM);
    if (!s_st || !s_save_buf) {
        return ESP_ERR_NO_MEM;
    }
    notify_core_init(s_st);
    s_mux = xSemaphoreCreateMutex();
    s_alerts = xQueueCreate(ALERT_QUEUE_LEN, sizeof(uint32_t));
    load();
    xTaskCreate(notify_task, "notify", 4096, NULL, 2, &s_task);
    return ESP_OK;
}

notify_result_t notify_post(const char *source, const char *ext_id, notify_prio_t prio, const char *title,
                            const char *detail, int64_t expires)
{
    static notify_item_t in;  // protegido por s_mux; evita ~700 B en la pila de quien llama
    xSemaphoreTake(s_mux, portMAX_DELAY);
    memset(&in, 0, sizeof(in));
    snprintf(in.source, sizeof(in.source), "%s", source ? source : "");
    snprintf(in.ext_id, sizeof(in.ext_id), "%s", ext_id ? ext_id : "");
    snprintf(in.title, sizeof(in.title), "%s", title ? title : "");
    snprintf(in.detail, sizeof(in.detail), "%s", detail ? detail : "");
    in.prio = (uint8_t)prio;
    in.expires = expires;
    uint32_t seq = 0;
    notify_result_t r = notify_core_post(s_st, &in, now_s(), &seq);
    xSemaphoreGive(s_mux);
    if (r != NOTIFY_REJECTED) {
        ESP_LOGI(TAG, "post %s/%s prio=%d -> %s (#%lu)", source, ext_id ? ext_id : "", prio,
                 r == NOTIFY_ADDED ? "added" : r == NOTIFY_UPDATED_ALERT ? "updated+alert" : "updated",
                 (unsigned long)seq);
        if (r == NOTIFY_ADDED || r == NOTIFY_UPDATED_ALERT) {
            xQueueSend(s_alerts, &seq, 0);  // si la cola está llena, la notificación sigue en el centro
        }
        changed();
    } else {
        ESP_LOGW(TAG, "post rejected (%s)", source ? source : "?");
    }
    return r;
}

#define LOCKED(expr)                              \
    ({                                            \
        xSemaphoreTake(s_mux, portMAX_DELAY);     \
        __typeof__(expr) _r = (expr);             \
        xSemaphoreGive(s_mux);                    \
        _r;                                       \
    })

bool notify_mark_read(uint32_t seq)
{
    bool r = LOCKED(notify_core_mark_read(s_st, seq));
    if (r) {
        changed();
    }
    return r;
}

bool notify_delete(uint32_t seq)
{
    bool r = LOCKED(notify_core_delete(s_st, seq));
    if (r) {
        changed();
    }
    return r;
}

void notify_clear(void)
{
    xSemaphoreTake(s_mux, portMAX_DELAY);
    notify_core_clear(s_st);
    xSemaphoreGive(s_mux);
    ESP_LOGI(TAG, "cleared");
    changed();
}

uint32_t notify_version(void) { return s_version; }
int notify_unread(void) { return LOCKED(notify_core_unread(s_st)); }
int notify_max_unread_prio(void) { return LOCKED(notify_core_max_unread_prio(s_st)); }
int notify_list(uint32_t *out, int max) { return LOCKED(notify_core_list(s_st, out, max)); }

bool notify_get(uint32_t seq, notify_item_t *out)
{
    xSemaphoreTake(s_mux, portMAX_DELAY);
    const notify_item_t *it = notify_core_get(s_st, seq);
    if (it) {
        *out = *it;
    }
    xSemaphoreGive(s_mux);
    return it != NULL;
}

bool notify_pop_alert(uint32_t *seq)
{
    return s_alerts && xQueueReceive(s_alerts, seq, 0) == pdTRUE;
}
