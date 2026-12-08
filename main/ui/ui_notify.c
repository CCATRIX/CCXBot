// CCXBot · notificaciones en pantalla: banner, centro y detalle (REQ-SIS-33..36)
// La forma de mostrar depende solo de la prioridad, nunca del origen (REQ-SIS-36).
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "notify.h"
#include "strings.h"
#include "theme.h"
#include "ui_priv.h"

#define BANNER_MS          8000   // REQ-SIS-33
#define CLEAR_CONFIRM_MS   4000

static lv_obj_t *s_banner;
static lv_obj_t *s_banner_title;
static lv_obj_t *s_banner_meta;
static lv_timer_t *s_banner_timer;
static uint32_t s_banner_seq;

static lv_obj_t *s_center;
static lv_obj_t *s_list;
static lv_obj_t *s_empty;
static lv_obj_t *s_clear_label;
static lv_timer_t *s_clear_timer;

static lv_obj_t *s_detail;
static lv_obj_t *s_d_bar;
static lv_obj_t *s_d_title;
static lv_obj_t *s_d_meta;
static lv_obj_t *s_d_body;
static lv_obj_t *s_d_expires;
static uint32_t s_detail_seq;

// «origen · hora». Hoy: solo la hora; otro día: fecha y hora.
static void meta_text(char *out, size_t size, const notify_item_t *it)
{
    char when[24];
    time_t now = time(NULL);
    struct tm a, b;
    time_t t = (time_t)it->time;
    localtime_r(&now, &a);
    localtime_r(&t, &b);
    bool today = a.tm_yday == b.tm_yday && a.tm_year == b.tm_year;
    ui_format_time(when, sizeof(when), it->time, today ? "%H:%M" : "%d %b %H:%M");
    snprintf(out, size, STR_FROM_FMT, it->source, when);
}

// --- banner (REQ-SIS-33) ---

static void banner_hide(void)
{
    if (s_banner) {
        lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_banner_timer) {
        lv_timer_delete(s_banner_timer);
        s_banner_timer = NULL;
    }
}

static void banner_timeout_cb(lv_timer_t *t)
{
    s_banner_timer = NULL;  // un solo disparo: LVGL lo borra
    lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
}

static void banner_click_cb(lv_event_t *e)
{
    uint32_t seq = s_banner_seq;
    banner_hide();
    ui_notify_open_detail(seq);  // abrirla la marca como leída
}

void ui_banner_show(uint32_t seq)
{
    notify_item_t it;
    if (!notify_get(seq, &it)) {
        return;
    }
    if (!s_banner) {
        s_banner = lv_obj_create(lv_layer_top());
        lv_obj_set_size(s_banner, 330, LV_SIZE_CONTENT);
        lv_obj_align(s_banner, LV_ALIGN_TOP_MID, 0, 26);
        lv_obj_set_style_radius(s_banner, 24, 0);
        lv_obj_set_style_bg_color(s_banner, CCX_SURFACE_ALT, 0);
        lv_obj_set_style_border_width(s_banner, 3, 0);
        lv_obj_set_style_pad_all(s_banner, 14, 0);
        lv_obj_set_style_pad_row(s_banner, 2, 0);
        lv_obj_set_flex_flow(s_banner, LV_FLEX_FLOW_COLUMN);
        lv_obj_remove_flag(s_banner, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(s_banner, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_banner, banner_click_cb, LV_EVENT_CLICKED, NULL);
        s_banner_title = ui_label(s_banner, &ccx_font_body, CCX_TEXT, "");
        lv_obj_set_width(s_banner_title, LV_PCT(100));
        lv_label_set_long_mode(s_banner_title, LV_LABEL_LONG_MODE_DOTS);
        s_banner_meta = ui_label(s_banner, &ccx_font_small, CCX_TEXT_2, "");
    }
    s_banner_seq = seq;
    lv_obj_set_style_border_color(s_banner, CCX_PRIO_COLOR(it.prio), 0);
    lv_label_set_text(s_banner_title, it.title);
    char meta[48];
    meta_text(meta, sizeof(meta), &it);
    lv_label_set_text(s_banner_meta, meta);
    lv_obj_remove_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_banner);
    if (s_banner_timer) {
        lv_timer_reset(s_banner_timer);
    } else {
        s_banner_timer = lv_timer_create(banner_timeout_cb, BANNER_MS, NULL);
        lv_timer_set_repeat_count(s_banner_timer, 1);
    }
}

// --- centro de notificaciones (REQ-SIS-35) ---

static void item_click_cb(lv_event_t *e)
{
    ui_notify_open_detail((uint32_t)(uintptr_t)lv_event_get_user_data(e));
}

static void item_gesture_cb(lv_event_t *e)
{
    // Deslizar un elemento hacia la izquierda lo borra.
    if (lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_LEFT) {
        lv_indev_wait_release(lv_indev_active());
        notify_delete((uint32_t)(uintptr_t)lv_event_get_user_data(e));
    }
}

static void rebuild_list(void)
{
    static uint32_t seqs[NOTIFY_MAX];
    int n = notify_list(seqs, NOTIFY_MAX);
    lv_obj_clean(s_list);
    if (n == 0) {
        lv_obj_remove_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i < n; i++) {
        notify_item_t it;
        if (!notify_get(seqs[i], &it)) {
            continue;
        }
        void *ud = (void *)(uintptr_t)it.seq;
        lv_obj_t *row = lv_obj_create(s_list);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_radius(row, 16, 0);
        lv_obj_set_style_bg_color(row, it.read ? CCX_SURFACE : CCX_SURFACE_ALT, 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_width(row, 6, 0);
        lv_obj_set_style_border_color(row, CCX_PRIO_COLOR(it.prio), 0);
        lv_obj_set_style_pad_all(row, 10, 0);
        lv_obj_set_style_pad_left(row, 16, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);  // el gesto lo atiende el elemento
        lv_obj_add_event_cb(row, item_click_cb, LV_EVENT_CLICKED, ud);
        lv_obj_add_event_cb(row, item_gesture_cb, LV_EVENT_GESTURE, ud);

        lv_obj_t *t = ui_label(row, &ccx_font_body, it.read ? CCX_TEXT_2 : CCX_TEXT, it.title);
        lv_obj_set_width(t, LV_PCT(100));
        lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
        char meta[48];
        meta_text(meta, sizeof(meta), &it);
        ui_label(row, &ccx_font_small, CCX_TEXT_2, meta);
    }
}

static void clear_revert_cb(lv_timer_t *t)
{
    s_clear_timer = NULL;
    lv_label_set_text(s_clear_label, STR_CLEAR_ALL);
}

static void clear_cb(lv_event_t *e)
{
    // «Clear all» pide un segundo toque (REQ-SIS-35).
    if (s_clear_timer) {
        lv_timer_delete(s_clear_timer);
        clear_revert_cb(NULL);
        notify_clear();
        return;
    }
    lv_label_set_text(s_clear_label, STR_CLEAR_CONFIRM);
    s_clear_timer = lv_timer_create(clear_revert_cb, CLEAR_CONFIRM_MS, NULL);
    lv_timer_set_repeat_count(s_clear_timer, 1);
}

static void center_gesture_cb(lv_event_t *e)
{
    lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_active());
    if (d == LV_DIR_TOP || d == LV_DIR_RIGHT) {
        lv_indev_wait_release(lv_indev_active());
        ui_show_main(LV_SCR_LOAD_ANIM_MOVE_TOP);
    }
}

static void create_center(void)
{
    s_center = ui_screen_new();
    lv_obj_add_event_cb(s_center, center_gesture_cb, LV_EVENT_GESTURE, NULL);

    lv_obj_t *title = ui_label(s_center, &ccx_font_title, CCX_ACCENT, STR_NOTIFICATIONS);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    s_list = lv_obj_create(s_center);
    lv_obj_set_size(s_list, 340, 270);
    lv_obj_align(s_list, LV_ALIGN_TOP_MID, 0, 88);
    lv_obj_set_style_bg_opa(s_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_list, 0, 0);
    lv_obj_set_style_pad_all(s_list, 0, 0);
    lv_obj_set_style_pad_row(s_list, 8, 0);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_OFF);

    s_empty = ui_label(s_center, &ccx_font_body, CCX_TEXT_2, STR_NO_NOTIFICATIONS);
    lv_obj_align(s_empty, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *clear = ui_button(s_center, STR_CLEAR_ALL, false, clear_cb, NULL);
    lv_obj_align(clear, LV_ALIGN_BOTTOM_MID, 0, -34);
    s_clear_label = lv_obj_get_child(clear, 0);
}

void ui_notify_open_center(void)
{
    if (!s_center) {
        create_center();
    }
    rebuild_list();
    lv_obj_scroll_to_y(s_list, 0, LV_ANIM_OFF);
    ui_load(s_center, LV_SCR_LOAD_ANIM_MOVE_BOTTOM);
}

// --- detalle (REQ-SIS-35) ---

static void detail_back_cb(lv_event_t *e)
{
    ui_notify_open_center();
}

static void detail_delete_cb(lv_event_t *e)
{
    notify_delete(s_detail_seq);
    ui_notify_open_center();
}

static void detail_gesture_cb(lv_event_t *e)
{
    if (lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_RIGHT) {
        lv_indev_wait_release(lv_indev_active());
        ui_notify_open_center();
    }
}

static void create_detail(void)
{
    s_detail = ui_screen_new();
    lv_obj_add_event_cb(s_detail, detail_gesture_cb, LV_EVENT_GESTURE, NULL);

    s_d_bar = lv_obj_create(s_detail);
    lv_obj_set_size(s_d_bar, 80, 6);
    lv_obj_set_style_radius(s_d_bar, 3, 0);
    lv_obj_set_style_border_width(s_d_bar, 0, 0);
    lv_obj_align(s_d_bar, LV_ALIGN_TOP_MID, 0, 40);

    s_d_title = ui_label(s_detail, &ccx_font_title, CCX_TEXT, "");
    lv_obj_set_width(s_d_title, 320);
    lv_obj_set_style_text_align(s_d_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_d_title, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(s_d_title, LV_ALIGN_TOP_MID, 0, 58);

    s_d_meta = ui_label(s_detail, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align_to(s_d_meta, s_d_title, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);

    lv_obj_t *box = lv_obj_create(s_detail);
    lv_obj_set_size(box, 340, 170);
    lv_obj_align(box, LV_ALIGN_CENTER, 0, 30);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_scroll_dir(box, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_OFF);
    s_d_body = ui_label(box, &ccx_font_body, CCX_TEXT, "");
    lv_obj_set_width(s_d_body, LV_PCT(100));
    lv_label_set_long_mode(s_d_body, LV_LABEL_LONG_MODE_WRAP);

    s_d_expires = ui_label(s_detail, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align(s_d_expires, LV_ALIGN_BOTTOM_MID, 0, -104);

    lv_obj_t *row = lv_obj_create(s_detail);
    lv_obj_set_size(row, 330, LV_SIZE_CONTENT);
    lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, -36);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    ui_button(row, STR_BACK, false, detail_back_cb, NULL);
    ui_button(row, STR_DELETE, false, detail_delete_cb, NULL);
}

void ui_notify_open_detail(uint32_t seq)
{
    notify_item_t it;
    if (!notify_get(seq, &it)) {
        ui_notify_open_center();
        return;
    }
    if (!s_detail) {
        create_detail();
    }
    s_detail_seq = seq;
    notify_mark_read(seq);
    lv_obj_set_style_bg_color(s_d_bar, CCX_PRIO_COLOR(it.prio), 0);
    lv_label_set_text(s_d_title, it.title);
    char meta[48];
    meta_text(meta, sizeof(meta), &it);
    lv_label_set_text(s_d_meta, meta);
    lv_obj_align_to(s_d_meta, s_d_title, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);
    lv_label_set_text(s_d_body, it.detail);
    if (it.expires > 0) {
        char when[24];
        ui_format_time(when, sizeof(when), it.expires, "%d %b %H:%M");
        lv_label_set_text_fmt(s_d_expires, STR_EXPIRES_FMT, when);
    } else {
        lv_label_set_text(s_d_expires, "");
    }
    ui_load(s_detail, LV_SCR_LOAD_ANIM_MOVE_LEFT);
}

void ui_notify_changed(void)
{
    if (s_center && lv_screen_active() == s_center) {
        rebuild_list();
    }
    if (s_detail && lv_screen_active() == s_detail) {
        notify_item_t it;
        if (!notify_get(s_detail_seq, &it)) {
            ui_notify_open_center();  // la borraron o caducó
        }
    }
}
