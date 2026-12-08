// CCXBot · comprobaciones de arranque de la placa (SPEC-001)
#include "board_check.h"

#include <stdbool.h>
#include "config.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_psram.h"

static const char *TAG = "board";

typedef struct {
    uint8_t addr;
    const char *name;
} expected_dev_t;

// REQ-BAS-06
void board_check_log_system(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    uint32_t flash_size = 0;
    esp_flash_get_size(NULL, &flash_size);

    ESP_LOGI(TAG, "firmware %s %s (ESP-IDF %s)", app->project_name, app->version, esp_get_idf_version());
    ESP_LOGI(TAG, "flash %lu MB, PSRAM %u MB",
             (unsigned long)(flash_size / (1024 * 1024)),
             (unsigned)(esp_psram_get_size() / (1024 * 1024)));
    ESP_LOGI(TAG, "free heap: internal %u B, PSRAM %u B",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

// REQ-BAS-07
int board_check_i2c_scan(i2c_master_bus_handle_t bus)
{
    static const expected_dev_t expected[] = CCX_I2C_EXPECTED_DEVICES;
    const size_t n_expected = sizeof(expected) / sizeof(expected[0]);
    bool found[sizeof(expected) / sizeof(expected[0])] = { false };
    int total = 0;

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 50) != ESP_OK) {
            continue;
        }
        const char *name = "?";
        for (size_t i = 0; i < n_expected; i++) {
            if (expected[i].addr == addr) {
                found[i] = true;
                name = expected[i].name;
            }
        }
        ESP_LOGI(TAG, "i2c 0x%02X %s", addr, name);
        total++;
    }

    int missing = 0;
    for (size_t i = 0; i < n_expected; i++) {
        if (!found[i]) {
            ESP_LOGW(TAG, "i2c 0x%02X %s missing", expected[i].addr, expected[i].name);
            missing++;
        }
    }
    ESP_LOGI(TAG, "i2c scan: %d devices, %d expected missing", total, missing);
    return missing;
}
