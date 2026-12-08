// CCXBot · arranque y diagnóstico (SPEC-003; base de la SPEC-001)
#include <stdio.h>
#include <time.h>

#include "board_check.h"
#include "bsp/esp-bsp.h"
#include "clock.h"
#include "config.h"
#include "display_orient.h"
#include "console.h"
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "motion.h"
#include "net.h"
#include "notify.h"
#include "nvs_flash.h"
#include "power.h"
#include "settings.h"
#include "sound.h"
#include "weather.h"
#include "mic.h"
#include "ui/ui.h"

static const char *TAG = "ccxbot";

// Memoria interna libre tras cada etapa del arranque (REQ-SIS-38)
static void log_mem(const char *stage)
{
    ESP_LOGI(TAG, "mem after %s: internal=%u largest=%u", stage,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
}

// REQ-SIS-15: BOOT (nivel bajo = pulsado) vuelve a Inicio.
static void boot_button_task(void *arg)
{
    const gpio_config_t io = {
        .pin_bit_mask = BIT64(CCX_PIN_BOOT_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    int last = 1;
    for (;;) {
        int level = gpio_get_level(CCX_PIN_BOOT_BUTTON);
        if (last == 1 && level == 0) {
            ESP_LOGI(TAG, "BOOT pressed: home");
            ui_request_home();
        }
        last = level;
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS needs erasing (%s)", esp_err_to_name(err));
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

// REQ-SIS-29: las notificaciones se guardan en la partición `storage` (FAT con nivelación de desgaste).
static bool mount_storage(void)
{
    static wl_handle_t wl = WL_INVALID_HANDLE;
    const esp_vfs_fat_mount_config_t cfg = {
        .format_if_mount_failed = true,
        .max_files = 4,
        .allocation_unit_size = 4096,
    };
    esp_err_t err = esp_vfs_fat_spiflash_mount_rw_wl(CCX_STORAGE_MOUNT, CCX_STORAGE_PARTITION, &cfg, &wl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "storage mount failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

// REQ-SIS-27: una línea de diagnóstico cada 60 s.
static void log_diag(void)
{
    net_status_t ns;
    net_status(&ns);
    pmu_status_t ps = {0};
    bool pmu = power_get(&ps);
    weather_status_t ws;
    weather_status(&ws);
    ui_presence_status_t ps_;
    ui_presence_status(&ps_);  // REQ-PRE-12
    mic_stats_t mst;
    mic_stats(&mst);
    static const char *const WX[] = {"no-location", "waiting", "fetching", "ok", "error"};
    static const char *const AL[] = {"no-zone", "no-service", "pending", "ok", "error"};
    ESP_LOGI(TAG,
             "diag: internal=%u min_internal=%u psram=%u | wifi=%s rssi=%d | vbus=%d bat=%d %d%% %umV chg=%d | "
             "time=%s (%s) | notif=%d unread | imu=%s | weather=%s%s alerts=%s(%d) | "
             "screen=%s%s floor=%.1fdB off=%lu on=%lu last=%s",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             ns.state == NET_STATE_CONNECTED ? "connected" : ns.setup_active ? "setup" : "offline", ns.rssi,
             pmu && ps.vbus_present, pmu && ps.battery_present, ps.battery_percent, ps.battery_mv,
             pmu && ps.charging, clock_valid() ? "valid" : "invalid", clock_source_str(clock_status().source),
             notify_unread(), motion_available() ? "ok" : "missing", WX[ws.state], ws.stale ? "/stale" : "",
             AL[ws.alerts], ws.alerts_active, ps_.off ? "off" : "on", ps_.night ? "/night" : "",
             (double)mst.floor_db, (unsigned long)ps_.offs, (unsigned long)ps_.wakes, pres_cause_name(ps_.cause));
}

void app_main(void)
{
    // REQ-SIS-02 (1): log del sistema (REQ-BAS-06)
    board_check_log_system();

    // REQ-SIS-02 (2): ajustes
    init_nvs();
    settings_init();
    settings_t s = settings_get();

    // Bus I2C único del BSP (REQ-CON-04) y escaneo (REQ-BAS-07). El expansor primero: gobierna los códecs.
    ESP_ERROR_CHECK(bsp_i2c_init());
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    bsp_io_expander_init();
    board_check_i2c_scan(bus);
    log_mem("i2c");

    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Notificaciones antes que la interfaz: el contador de Inicio las lee al crearse.
    if (mount_storage()) {
        notify_init(CCX_NOTIFY_FILE);
    } else {
        notify_init("/dev/null");
    }

    // Hora del RTC antes de la primera pantalla, para no mostrar «--:--» si ya hay hora (REQ-SIS-23).
    clock_init(bus, CCX_RTC_I2C_ADDR);
    log_mem("storage+clock");

    // Clima: configuración y caché antes de la interfaz, que las muestra sin esperar a la red (REQ-CLI-06)
    weather_init(CCX_WEATHER_FILE);

    // REQ-SIS-02 (3 y 4): brillo guardado y pantalla de Inicio, sin esperar a la red.
    // REQ-CAR-19: la orientación de panel y táctil la ponen los ganchos de main/display_bus.c
    lv_display_t *disp = bsp_display_start();
    log_mem("display");
    if (disp == NULL) {
        ESP_LOGE(TAG, "display init failed");
    } else if (bsp_display_lock(CCX_DISPLAY_LOCK_WAIT_FOREVER) == ESP_OK) {
        // REQ-CON-04: LVGL y el comando de brillo solo con el lock tomado. Ojo: en el adaptador, 0 = no esperar.
        bsp_display_brightness_set(s.brightness);
        ui_init();
        bsp_display_unlock();
        log_mem("ui");
    } else {
        ESP_LOGE(TAG, "could not take display lock, UI not created");
    }

    // REQ-SIS-02 (3): volumen guardado
    sound_init(s.volume);
    log_mem("sound");
    // SPEC-005: micrófonos para la presencia, después del altavoz (comparten I2S0)
    ui_presence_start_mic();
    log_mem("mic");
    power_start(bus);
    motion_start(bus, CCX_IMU_I2C_ADDR);  // sin IMU, la cara sigue sin reacción al agitado (REQ-CAR-13)

    // Red y hora en segundo plano (REQ-SIS-02)
    net_init();
    log_mem("net");
    clock_start_sntp();

    xTaskCreate(boot_button_task, "boot_btn", 3072, NULL, 5, NULL);
    console_start();
    log_mem("console");

    for (;;) {
        log_diag();
        vTaskDelay(pdMS_TO_TICKS(CCX_DIAG_PERIOD_MS));
    }
}
