// CCXBot · energía (REQ-SIS-26, REQ-SIS-37)
#include "power.h"

#include <stdio.h>
#include "config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "notify.h"
#include "power_logic.h"
#include "strings.h"

static const char *TAG = "power";
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static pmu_status_t s_st;
static bool s_ok;

static void power_task(void *arg)
{
    battery_alert_t alert = {0};
    for (;;) {
        pmu_status_t st;
        if (pmu_read(&st) == ESP_OK) {
            portENTER_CRITICAL(&s_lock);
            s_st = st;
            s_ok = true;
            portEXIT_CRITICAL(&s_lock);
            // REQ-SIS-37: mismo identificador para que «urgente» actualice a «aviso».
            int prio = battery_alert_step(&alert, st.battery_present, st.vbus_present, st.battery_percent);
            if (prio) {
                char detail[96];
                snprintf(detail, sizeof(detail), prio == 2 ? STR_BATTERY_CRIT_DETAIL : STR_BATTERY_LOW_DETAIL,
                         st.battery_percent);
                notify_post("system", "battery", prio == 2 ? NOTIFY_PRIO_URGENT : NOTIFY_PRIO_WARNING,
                            prio == 2 ? STR_BATTERY_CRIT_TITLE : STR_BATTERY_LOW_TITLE, detail, 0);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(CCX_PMU_PERIOD_MS));
    }
}

void power_start(i2c_master_bus_handle_t bus)
{
    if (pmu_init(bus, CCX_PMU_I2C_ADDR) != ESP_OK) {
        ESP_LOGE(TAG, "PMU not available");
        return;
    }
    xTaskCreate(power_task, "power", 3072, NULL, 3, NULL);
}

bool power_get(pmu_status_t *out)
{
    portENTER_CRITICAL(&s_lock);
    *out = s_st;
    bool ok = s_ok;
    portEXIT_CRITICAL(&s_lock);
    return ok;
}
