// CCXBot · ajustes persistentes en NVS (REQ-SIS-04..07)
#include "settings.h"

#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"

#define NS          "settings"
#define K_VERSION   "ver"
#define K_BRIGHT    "bright"
#define K_VOLUME    "vol"
#define K_TZ_NAME   "tz_name"
#define K_TZ_POSIX  "tz_posix"
#define K_NTP       "ntp"

static const char *TAG = "settings";
static settings_t s_cur;
static SemaphoreHandle_t s_mux;

static void load_int(nvs_handle_t h, const char *key, int *dst, int def)
{
    int32_t v;
    if (nvs_get_i32(h, key, &v) == ESP_OK) {
        *dst = (int)v;
    } else {
        ESP_LOGW(TAG, "'%s' missing, default %d", key, def);
        *dst = def;
    }
}

static void load_str(nvs_handle_t h, const char *key, char *dst, size_t size, const char *def)
{
    size_t len = size;
    if (nvs_get_str(h, key, dst, &len) != ESP_OK) {
        ESP_LOGW(TAG, "'%s' missing, default '%s'", key, def);
        settings_copy_str(dst, size, def);
    }
}

esp_err_t settings_init(void)
{
    s_mux = xSemaphoreCreateMutex();
    settings_t d;
    settings_defaults(&d);
    s_cur = d;

    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s, using defaults", esp_err_to_name(err));
        return err;
    }
    uint8_t ver = 0;
    bool has_ver = nvs_get_u8(h, K_VERSION, &ver) == ESP_OK;
    if (has_ver && ver != SETTINGS_SCHEMA_VERSION) {
        // REQ-SIS-06: versión de esquema desconocida → valores por defecto.
        ESP_LOGW(TAG, "schema version %u unknown (expected %d), using defaults", ver, SETTINGS_SCHEMA_VERSION);
    } else {
        load_int(h, K_BRIGHT, &s_cur.brightness, d.brightness);
        load_int(h, K_VOLUME, &s_cur.volume, d.volume);
        load_str(h, K_TZ_NAME, s_cur.tz_name, sizeof(s_cur.tz_name), d.tz_name);
        load_str(h, K_TZ_POSIX, s_cur.tz_posix, sizeof(s_cur.tz_posix), d.tz_posix);
        load_str(h, K_NTP, s_cur.ntp_server, sizeof(s_cur.ntp_server), d.ntp_server);
        int fixed = settings_sanitize(&s_cur);
        if (fixed) {
            ESP_LOGW(TAG, "%d stored value(s) out of range, defaults used", fixed);
        }
    }
    if (!has_ver || ver != SETTINGS_SCHEMA_VERSION) {
        nvs_set_u8(h, K_VERSION, SETTINGS_SCHEMA_VERSION);
        nvs_commit(h);
    }
    nvs_close(h);
    ESP_LOGI(TAG, "brightness=%d volume=%d tz=%s ntp=%s", s_cur.brightness, s_cur.volume, s_cur.tz_name,
             s_cur.ntp_server);
    return ESP_OK;
}

settings_t settings_get(void)
{
    xSemaphoreTake(s_mux, portMAX_DELAY);
    settings_t c = s_cur;
    xSemaphoreGive(s_mux);
    return c;
}

static esp_err_t save_int(const char *key, int v)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_i32(h, key, v);
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save '%s' failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

static esp_err_t save_strs(const char *k1, const char *v1, const char *k2, const char *v2)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_str(h, k1, v1);
        if (err == ESP_OK && k2) {
            err = nvs_set_str(h, k2, v2);
        }
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "save '%s' failed: %s", k1, esp_err_to_name(err));
    }
    return err;
}

esp_err_t settings_set_brightness(int v, bool persist)
{
    if (!settings_brightness_valid(v)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(s_mux, portMAX_DELAY);
    s_cur.brightness = v;
    xSemaphoreGive(s_mux);
    if (persist) {
        ESP_LOGI(TAG, "brightness=%d saved", v);
        return save_int(K_BRIGHT, v);
    }
    return ESP_OK;
}

esp_err_t settings_set_volume(int v, bool persist)
{
    if (!settings_volume_valid(v)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(s_mux, portMAX_DELAY);
    s_cur.volume = v;
    xSemaphoreGive(s_mux);
    if (persist) {
        ESP_LOGI(TAG, "volume=%d saved", v);
        return save_int(K_VOLUME, v);
    }
    return ESP_OK;
}

esp_err_t settings_set_tz(const char *name, const char *posix)
{
    if (!settings_tz_valid(name, posix)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(s_mux, portMAX_DELAY);
    settings_copy_str(s_cur.tz_name, sizeof(s_cur.tz_name), name);
    settings_copy_str(s_cur.tz_posix, sizeof(s_cur.tz_posix), posix);
    xSemaphoreGive(s_mux);
    ESP_LOGI(TAG, "tz=%s saved", name);
    return save_strs(K_TZ_NAME, name, K_TZ_POSIX, posix);
}

esp_err_t settings_set_ntp(const char *host)
{
    if (!settings_ntp_valid(host)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(s_mux, portMAX_DELAY);
    settings_copy_str(s_cur.ntp_server, sizeof(s_cur.ntp_server), host);
    xSemaphoreGive(s_mux);
    return save_strs(K_NTP, host, NULL, NULL);
}
