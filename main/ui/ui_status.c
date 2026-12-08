// CCXBot · pantalla de Estado (REQ-SIS-10)
#include <stdio.h>
#include "clock.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "net.h"
#include "pmu.h"
#include "power.h"
#include "strings.h"
#include "theme.h"
#include "ui_priv.h"

static lv_obj_t *s_body;
static uint32_t s_last_ms;

void ui_status_tick(void)
{
    // REQ-SIS-10: se refresca cada segundo mientras está visible.
    if (lv_tick_elaps(s_last_ms) < 1000) {
        return;
    }
    s_last_ms = lv_tick_get();

    net_status_t ns;
    net_status(&ns);
    char wifi[64], ip[32], sig[24];
    if (ns.state == NET_STATE_CONNECTED) {
        snprintf(wifi, sizeof(wifi), "%s", ns.ssid);
        snprintf(ip, sizeof(ip), "%s", ns.ip);
        snprintf(sig, sizeof(sig), "%d dBm", ns.rssi);
    } else {
        snprintf(wifi, sizeof(wifi), "%s", ns.state == NET_STATE_NO_CONFIG ? STR_NO_NETWORK : STR_CONNECTING);
        snprintf(ip, sizeof(ip), "-");
        snprintf(sig, sizeof(sig), "-");
    }

    clock_status_t cs = clock_status();
    char tm[40];
    if (clock_valid()) {
        snprintf(tm, sizeof(tm), STR_SYNCED_FROM, clock_source_str(cs.source));
    } else {
        snprintf(tm, sizeof(tm), STR_NOT_SYNCED);
    }

    pmu_status_t ps;
    char bat[48], pwr[32];
    if (power_get(&ps) && ps.battery_present) {
        snprintf(bat, sizeof(bat), "%d%% · %u mV%s", ps.battery_percent, ps.battery_mv,
                 ps.charging ? " · " STR_CHARGING : "");
    } else {
        snprintf(bat, sizeof(bat), STR_NO_BATTERY);
    }
    snprintf(pwr, sizeof(pwr), "%s", ps.vbus_present ? STR_USB_POWER : STR_ON_BATTERY);

    lv_label_set_text_fmt(s_body,
                          "%s: %s\n%s: %s\n%s: %s\n%s: %s\n%s: %s\n%s: %s\n%s: %s\n%s: %u KB / %u KB",
                          STR_STATUS_VERSION, esp_app_get_description()->version,
                          STR_STATUS_WIFI, wifi, STR_STATUS_IP, ip, STR_STATUS_SIGNAL, sig,
                          STR_STATUS_TIME, tm, STR_STATUS_BATTERY, bat, STR_STATUS_POWER, pwr,
                          STR_STATUS_MEMORY,
                          (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                          (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

void ui_status_create(lv_obj_t *tile)
{
    lv_obj_t *title = ui_label(tile, &ccx_font_title, CCX_ACCENT, STR_STATUS_TITLE);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 52);

    s_body = ui_label(tile, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_set_width(s_body, 330);
    lv_label_set_long_mode(s_body, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_line_space(s_body, 6, 0);
    lv_obj_align(s_body, LV_ALIGN_TOP_MID, 0, 112);
    s_last_ms = lv_tick_get() - 1000;
}
