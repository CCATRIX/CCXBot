// CCXBot · presencia: ajustes en NVS (REQ-PRE-10)
#include "presence.h"

#include "esp_log.h"
#include "nvs.h"

#define NS "presence"

static const char *TAG = "presence";

void presence_cfg_load(pres_cfg_t *c, float *floor_db)
{
    pres_cfg_defaults(c);
    *floor_db = PRES_FLOOR_DEFAULT;
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        return;  // primera vez: valores por defecto
    }
    uint8_t b;
    int16_t i16;
    int32_t i32;
    if (nvs_get_u8(h, "enabled", &b) == ESP_OK) c->enabled = b;
    if (nvs_get_u8(h, "night", &b) == ESP_OK) c->night = b;
    if (nvs_get_i16(h, "off_min", &i16) == ESP_OK) c->off_min = i16;
    if (nvs_get_i16(h, "night_from", &i16) == ESP_OK) c->night_from = i16;
    if (nvs_get_i16(h, "night_to", &i16) == ESP_OK) c->night_to = i16;
    if (nvs_get_i16(h, "margin_db", &i16) == ESP_OK) c->margin_db = i16;
    if (nvs_get_i32(h, "wake_ms", &i32) == ESP_OK) c->wake_ms = (int)i32;
    if (nvs_get_i16(h, "motion_mg", &i16) == ESP_OK) c->motion_mg = i16;
    if (nvs_get_i16(h, "home_s", &i16) == ESP_OK) c->home_s = i16;  // SPEC-008
    if (nvs_get_i16(h, "floor", &i16) == ESP_OK && i16 >= -1000 && i16 <= 0) *floor_db = i16 / 10.0f;
    nvs_close(h);
    int fixed = pres_cfg_sanitize(c);
    if (fixed) {
        ESP_LOGW(TAG, "%d setting(s) out of range: using defaults", fixed);
    }
}

esp_err_t presence_cfg_save(const pres_cfg_t *c)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    nvs_set_u8(h, "enabled", c->enabled);
    nvs_set_u8(h, "night", c->night);
    nvs_set_i16(h, "off_min", (int16_t)c->off_min);
    nvs_set_i16(h, "night_from", (int16_t)c->night_from);
    nvs_set_i16(h, "night_to", (int16_t)c->night_to);
    nvs_set_i16(h, "margin_db", (int16_t)c->margin_db);
    nvs_set_i32(h, "wake_ms", c->wake_ms);
    nvs_set_i16(h, "motion_mg", (int16_t)c->motion_mg);
    nvs_set_i16(h, "home_s", (int16_t)c->home_s);
    err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t presence_floor_save(float floor_db)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_i16(h, "floor", (int16_t)(floor_db * 10));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}
