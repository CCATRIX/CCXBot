// CCXBot · pantalla de Ajustes (REQ-SIS-07, REQ-SIS-11)
#include <stdio.h>
#include "bsp/esp-bsp.h"
#include "esp_system.h"
#include "net.h"
#include "settings.h"
#include "sound.h"
#include "strings.h"
#include "theme.h"
#include "ui_priv.h"

#define RESTART_CONFIRM_MS 4000

static lv_obj_t *s_scr;
static lv_obj_t *s_bright;
static lv_obj_t *s_volume;
static lv_obj_t *s_wifi;
static lv_obj_t *s_tz;
static lv_obj_t *s_restart_label;
static lv_timer_t *s_restart_timer;
static uint32_t s_last_ms;

static void style_slider(lv_obj_t *sl)
{
    lv_obj_set_width(sl, 280);
    lv_obj_set_style_bg_color(sl, CCX_SURFACE_ALT, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, CCX_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, CCX_ACCENT, LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 6, LV_PART_KNOB);
}

static void bright_cb(lv_event_t *e)
{
    // REQ-SIS-07: se aplica al momento y se guarda al soltar. Estamos en el contexto de LVGL, con el lock tomado,
    // como exige el comando de brillo del panel.
    int v = lv_slider_get_value(s_bright);
    bool persist = lv_event_get_code(e) == LV_EVENT_RELEASED;
    bsp_display_brightness_set(v);
    settings_set_brightness(v, persist);
}

static void volume_cb(lv_event_t *e)
{
    int v = lv_slider_get_value(s_volume);
    bool persist = lv_event_get_code(e) == LV_EVENT_RELEASED;
    sound_set_volume(v);
    settings_set_volume(v, persist);
}

static void test_sound_cb(lv_event_t *e)
{
    sound_play(SOUND_TEST);
}

static void setup_cb(lv_event_t *e)
{
    net_setup_start();  // la pantalla de configuración se abre sola (ui_setup_sync)
}

static void restart_revert_cb(lv_timer_t *t)
{
    s_restart_timer = NULL;
    lv_label_set_text(s_restart_label, STR_RESTART);
}

static void restart_cb(lv_event_t *e)
{
    // REQ-SIS-11: reiniciar pide un segundo toque en menos de 4 s.
    if (s_restart_timer) {
        esp_restart();
    }
    lv_label_set_text(s_restart_label, STR_RESTART_CONFIRM);
    s_restart_timer = lv_timer_create(restart_revert_cb, RESTART_CONFIRM_MS, NULL);
    lv_timer_set_repeat_count(s_restart_timer, 1);
}

static void close_settings(void)
{
    ui_show_main(LV_SCR_LOAD_ANIM_MOVE_RIGHT);
}

static void done_cb(lv_event_t *e)
{
    close_settings();
}

static void gesture_cb(lv_event_t *e)
{
    if (lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_RIGHT) {
        lv_indev_wait_release(lv_indev_active());
        close_settings();
    }
}

static lv_obj_t *section(lv_obj_t *parent, const char *title)
{
    lv_obj_t *l = ui_label(parent, &ccx_font_small, CCX_TEXT_2, title);
    lv_obj_set_style_pad_top(l, 14, 0);
    return l;
}

static void refresh(void)
{
    settings_t s = settings_get();
    net_status_t ns;
    net_status(&ns);
    lv_label_set_text_fmt(s_wifi, "%s", ns.state == NET_STATE_CONNECTED ? ns.ssid
                                        : ns.state == NET_STATE_NO_CONFIG ? STR_NO_NETWORK : STR_NOT_CONNECTED);
    lv_label_set_text(s_tz, s.tz_name);
}

void ui_settings_tick(void)
{
    if (s_scr && lv_screen_active() == s_scr && lv_tick_elaps(s_last_ms) >= 1000) {
        s_last_ms = lv_tick_get();
        refresh();
    }
}

static void create(void)
{
    s_scr = ui_screen_new();
    lv_obj_add_event_cb(s_scr, gesture_cb, LV_EVENT_GESTURE, NULL);

    // Columna desplazable dentro de la zona útil de la pantalla redonda.
    lv_obj_t *col = lv_obj_create(s_scr);
    lv_obj_set_size(col, 360, 466);
    lv_obj_center(col);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_top(col, 48, 0);
    lv_obj_set_style_pad_bottom(col, 90, 0);
    lv_obj_set_style_pad_row(col, 8, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(col, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(col, LV_SCROLLBAR_MODE_OFF);

    ui_label(col, &ccx_font_title, CCX_ACCENT, STR_SETTINGS_TITLE);

    settings_t s = settings_get();
    section(col, STR_BRIGHTNESS);
    s_bright = lv_slider_create(col);
    style_slider(s_bright);
    lv_slider_set_range(s_bright, SETTINGS_BRIGHTNESS_MIN, SETTINGS_BRIGHTNESS_MAX);
    lv_slider_set_value(s_bright, s.brightness, LV_ANIM_OFF);
    lv_obj_add_event_cb(s_bright, bright_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_bright, bright_cb, LV_EVENT_RELEASED, NULL);

    section(col, STR_VOLUME);
    s_volume = lv_slider_create(col);
    style_slider(s_volume);
    lv_slider_set_range(s_volume, SETTINGS_VOLUME_MIN, SETTINGS_VOLUME_MAX);
    lv_slider_set_value(s_volume, s.volume, LV_ANIM_OFF);
    lv_obj_add_event_cb(s_volume, volume_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_volume, volume_cb, LV_EVENT_RELEASED, NULL);
    ui_button(col, STR_TEST_SOUND, false, test_sound_cb, NULL);

    section(col, STR_WIFI);
    s_wifi = ui_label(col, &ccx_font_body, CCX_TEXT, "");
    ui_button(col, STR_SETUP_NETWORK, false, setup_cb, NULL);

    section(col, STR_TIME_ZONE);
    s_tz = ui_label(col, &ccx_font_body, CCX_TEXT, "");

    lv_obj_t *restart = ui_button(col, STR_RESTART, false, restart_cb, NULL);
    lv_obj_set_style_margin_top(restart, 18, 0);
    s_restart_label = lv_obj_get_child(restart, 0);

    ui_button(col, STR_DONE, true, done_cb, NULL);
}

void ui_settings_open(void)
{
    if (!s_scr) {
        create();
    }
    settings_t s = settings_get();
    lv_slider_set_value(s_bright, s.brightness, LV_ANIM_OFF);
    lv_slider_set_value(s_volume, s.volume, LV_ANIM_OFF);
    refresh();
    lv_obj_scroll_to_y(lv_obj_get_child(s_scr, 0), 0, LV_ANIM_OFF);
    ui_load(s_scr, LV_SCR_LOAD_ANIM_MOVE_LEFT);
}
