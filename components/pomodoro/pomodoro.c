// CCXBot · pomodoro: ajustes y contador del día en NVS (SPEC-007, REQ-POM-17, REQ-POM-18)
#include "pomodoro.h"

#include "esp_log.h"
#include "nvs.h"

#define NS "pomodoro"

static const char *TAG = "pomodoro";

void pomodoro_cfg_load(pom_cfg_t *c)
{
    pom_cfg_defaults(c);
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        return;  // primera vez: valores por defecto
    }
    int16_t v;
    uint8_t b;
    if (nvs_get_i16(h, "work_min", &v) == ESP_OK) c->work_min = v;
    if (nvs_get_i16(h, "short_min", &v) == ESP_OK) c->short_min = v;
    if (nvs_get_i16(h, "long_min", &v) == ESP_OK) c->long_min = v;
    if (nvs_get_i16(h, "cycle", &v) == ESP_OK) c->cycle = v;
    if (nvs_get_u8(h, "sound", &b) == ESP_OK) c->sound = b;
    nvs_close(h);
    int fixed = pom_cfg_sanitize(c);
    if (fixed) {
        ESP_LOGW(TAG, "%d setting(s) out of range: using defaults", fixed);
    }
}

esp_err_t pomodoro_cfg_save(const pom_cfg_t *c)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    nvs_set_i16(h, "work_min", (int16_t)c->work_min);
    nvs_set_i16(h, "short_min", (int16_t)c->short_min);
    nvs_set_i16(h, "long_min", (int16_t)c->long_min);
    nvs_set_i16(h, "cycle", (int16_t)c->cycle);
    nvs_set_u8(h, "sound", c->sound);
    err = nvs_commit(h);
    nvs_close(h);
    return err;
}

void pomodoro_today_load(int *today, int32_t *day)
{
    *today = 0;
    *day = 0;
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;
    int16_t v;
    int32_t d;
    if (nvs_get_i16(h, "today", &v) == ESP_OK && v >= 0) *today = v;
    if (nvs_get_i32(h, "day", &d) == ESP_OK) *day = d;
    nvs_close(h);
}

esp_err_t pomodoro_today_save(int today, int32_t day)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    nvs_set_i16(h, "today", (int16_t)today);
    nvs_set_i32(h, "day", day);
    err = nvs_commit(h);
    nvs_close(h);
    return err;
}
