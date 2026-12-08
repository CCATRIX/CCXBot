// CCXBot · pantalla de Inicio (REQ-SIS-09, REQ-SIS-11, REQ-SIS-24, REQ-SIS-34, REQ-SIS-35) y clima breve (REQ-CLI-14)
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "clock.h"
#include "net.h"
#include "notify.h"
#include "pmu.h"
#include "power.h"
#include "strings.h"
#include "theme.h"
#include "ui_priv.h"

#define SWIPE_DOWN_ZONE_PX 130  // el gesto hacia abajo debe empezar en la parte superior (REQ-SIS-35)

static lv_obj_t *s_time;
static lv_obj_t *s_date;
static lv_obj_t *s_weather;  // REQ-CLI-14: temperatura y humedad bajo la fecha
static lv_obj_t *s_icons;
static lv_obj_t *s_badge;
static lv_obj_t *s_badge_label;
static lv_point_t s_press;
static char s_last_time[8];
static uint32_t s_last_icons_ms;

static const char *battery_symbol(int pct)
{
    return pct >= 80 ? LV_SYMBOL_BATTERY_FULL : pct >= 55 ? LV_SYMBOL_BATTERY_3 : pct >= 30 ? LV_SYMBOL_BATTERY_2
           : pct >= 10 ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_EMPTY;
}

static void update_icons(void)
{
    // REQ-SIS-09: WiFi y batería. Sin conexión, el icono de WiFi va apagado (REQ-SIS-18).
    net_status_t ns;
    net_status(&ns);
    pmu_status_t ps;
    bool have_pmu = power_get(&ps);
    char txt[48];
    if (have_pmu && ps.battery_present) {
        snprintf(txt, sizeof(txt), "%s   %s%s", LV_SYMBOL_WIFI, ps.vbus_present ? LV_SYMBOL_CHARGE " " : "",
                 battery_symbol(ps.battery_percent));
    } else {
        snprintf(txt, sizeof(txt), "%s   %s", LV_SYMBOL_WIFI, LV_SYMBOL_USB);
    }
    lv_label_set_text(s_icons, txt);
    lv_obj_set_style_text_color(s_icons, ns.state == NET_STATE_CONNECTED ? CCX_TEXT_2 : CCX_TEXT_MUTED, 0);
    lv_obj_set_style_text_opa(s_icons, ns.state == NET_STATE_CONNECTED ? LV_OPA_COVER : LV_OPA_60, 0);
}

void ui_home_tick(void)
{
    char t[8];
    ui_format_time(t, sizeof(t), (int64_t)time(NULL), "%H:%M");  // REQ-SIS-24: "--:--" sin hora válida
    if (strcmp(t, s_last_time) != 0) {
        strcpy(s_last_time, t);
        lv_label_set_text(s_time, t);
        char d[32];
        ui_format_time(d, sizeof(d), (int64_t)time(NULL), "%a %d %b");
        lv_label_set_text(s_date, clock_valid() ? d : "");
    }
    if (lv_tick_elaps(s_last_icons_ms) >= 1000) {
        s_last_icons_ms = lv_tick_get();
        update_icons();
    }
}

void ui_home_weather(bool has, float temp, float humidity, bool stale)
{
    // REQ-CLI-14: lo justo para un vistazo; el detalle está en Ahora y Días. Sin dato, no se muestra nada.
    if (!has) {
        lv_obj_add_flag(s_weather, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    int t = (int)lroundf(temp);
    lv_label_set_text_fmt(s_weather, "%d\xC2\xB0" "C   Hum %d%%", t == 0 ? 0 : t, (int)lroundf(humidity));
    lv_obj_set_style_text_color(s_weather, stale ? CCX_WARN : CCX_TEXT_2, 0);  // dato antiguo (REQ-CLI-06)
    lv_obj_remove_flag(s_weather, LV_OBJ_FLAG_HIDDEN);
}

void ui_home_notify_changed(void)
{
    // REQ-SIS-34: número de no leídas, con el color de la prioridad más alta.
    int n = notify_unread();
    if (n == 0) {
        lv_obj_add_flag(s_badge, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    int p = notify_max_unread_prio();
    lv_obj_set_style_bg_color(s_badge, CCX_PRIO_COLOR(p), 0);
    // Blanco sobre rojo (5,1:1); negro sobre ámbar (5,8:1) y sobre navy-200 (13,9:1). SPEC-002
    lv_obj_set_style_text_color(s_badge_label, p >= NOTIFY_PRIO_URGENT ? CCX_TEXT : CCX_BG, 0);
    lv_label_set_text_fmt(s_badge_label, LV_SYMBOL_BELL " %d", n);
    lv_obj_remove_flag(s_badge, LV_OBJ_FLAG_HIDDEN);
}

static void home_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (code == LV_EVENT_PRESSED) {
        lv_indev_get_point(indev, &s_press);
    } else if (code == LV_EVENT_GESTURE) {
        // REQ-SIS-35: deslizar hacia abajo desde arriba abre el centro de notificaciones.
        if (lv_indev_get_gesture_dir(indev) == LV_DIR_BOTTOM && s_press.y < SWIPE_DOWN_ZONE_PX) {
            lv_indev_wait_release(indev);
            ui_notify_open_center();
        }
    } else if (code == LV_EVENT_LONG_PRESSED) {
        // REQ-SIS-11: pulsación larga en Inicio abre Ajustes.
        lv_indev_wait_release(indev);
        ui_settings_open();
    }
}

static void badge_cb(lv_event_t *e)
{
    ui_notify_open_center();
}

void ui_home_gestures(lv_obj_t *tile)
{
    lv_obj_remove_flag(tile, LV_OBJ_FLAG_GESTURE_BUBBLE);  // los gestos los atiende el propio tile
    lv_obj_add_event_cb(tile, home_event_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(tile, home_event_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(tile, home_event_cb, LV_EVENT_LONG_PRESSED, NULL);
}

void ui_home_create(lv_obj_t *tile)
{
    ui_home_gestures(tile);

    s_icons = ui_label(tile, &lv_font_montserrat_20, CCX_TEXT_2, "");
    lv_obj_align(s_icons, LV_ALIGN_TOP_MID, 0, 62);

    s_time = ui_label(tile, &ccx_font_clock, CCX_TEXT, STR_NO_TIME);
    lv_obj_align(s_time, LV_ALIGN_CENTER, 0, -18);

    s_date = ui_label(tile, &ccx_font_body, CCX_TEXT_2, "");
    lv_obj_align(s_date, LV_ALIGN_CENTER, 0, 62);

    s_weather = ui_label(tile, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align(s_weather, LV_ALIGN_CENTER, 0, 98);
    lv_obj_add_flag(s_weather, LV_OBJ_FLAG_HIDDEN);

    s_badge = lv_obj_create(tile);
    lv_obj_set_size(s_badge, LV_SIZE_CONTENT, 44);
    lv_obj_set_style_radius(s_badge, 22, 0);
    lv_obj_set_style_border_width(s_badge, 0, 0);
    lv_obj_set_style_pad_hor(s_badge, 16, 0);
    lv_obj_set_style_pad_ver(s_badge, 0, 0);
    lv_obj_remove_flag(s_badge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(s_badge, LV_ALIGN_BOTTOM_MID, 0, -58);
    lv_obj_add_event_cb(s_badge, badge_cb, LV_EVENT_CLICKED, NULL);
    s_badge_label = ui_label(s_badge, &ccx_font_body, CCX_BG, "");
    lv_obj_center(s_badge_label);
    lv_obj_add_flag(s_badge, LV_OBJ_FLAG_HIDDEN);

    update_icons();
}
