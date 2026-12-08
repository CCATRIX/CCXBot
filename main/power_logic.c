// CCXBot · avisos de batería baja (REQ-SIS-37). Sin dependencias de ESP-IDF.
#include "power_logic.h"

#define LOW_PERCENT      15
#define CRITICAL_PERCENT 5

int battery_alert_step(battery_alert_t *st, bool battery_present, bool usb_power, int percent)
{
    if (!battery_present || usb_power || percent < 0) {
        st->level = 0;
        return 0;
    }
    if (percent < CRITICAL_PERCENT && st->level < 2) {
        st->level = 2;
        return 2;
    }
    if (percent < LOW_PERCENT && st->level < 1) {
        st->level = 1;
        return 1;
    }
    return 0;
}
