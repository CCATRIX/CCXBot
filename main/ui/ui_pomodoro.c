// CCXBot · pantalla Pomodoro y su encaje con la cara, el sonido, la presencia y las notificaciones (SPEC-007)
// La decisión es de components/pomodoro (lógica pura); aquí solo se dibuja y se reacciona a sus eventos.
// Todo corre en la tarea de LVGL (temporizador central de ui.c) o con el lock tomado (consola).
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "clock.h"
#include "esp_log.h"
#include "face_geom.h"
#include "notify.h"
#include "pomodoro.h"
#include "sound.h"
#include "theme.h"
#include "ui.h"
#include "ui_priv.h"

#define RING_W        14     // REQ-POM-08: anillo de progreso junto al borde
#define THIN_W        5      // REQ-POM-10: anillo fino en las demás pantallas
#define ARC_STEPS     1000
#define SHOW_AFTER_WAKE_MS 8000  // REQ-POM-13: tras despertar, la pantalla Pomodoro unos segundos
#define MAX_DOTS      8
#define HELD_MAX      8

static const char *TAG = "pomodoro";

static pom_cfg_t s_cfg;
static pom_t s_pom;
static bool s_test;
static lv_obj_t *s_tile;
static lv_obj_t *s_ring;
static lv_obj_t *s_thin;
static lv_obj_t *s_phase;
static lv_obj_t *s_time;
static lv_obj_t *s_dots_box;
static lv_obj_t *s_dots[MAX_DOTS];
static lv_obj_t *s_hint;
static lv_obj_t *s_today;
static lv_obj_t *s_menu;
static uint32_t s_return_at;     // 0 = no volver a la cara
static uint32_t s_held[HELD_MAX];  // notificaciones de información guardadas durante el trabajo (REQ-POM-15)
static int s_n_held;
static int s_last_ring = -1, s_last_thin = -1;
static char s_last_time[16];
static bool s_focus_shown;

// --- utilidades ---

static int32_t today_key(void)
{
    if (!clock_valid()) {
        return 0;
    }
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    return (lt.tm_year + 1900) * 10000 + (lt.tm_mon + 1) * 100 + lt.tm_mday;
}

static lv_color_t phase_color(pom_phase_t ph)
{
    // Trabajo en naranja de acento; descansos en verde (solo anillo y puntos, no texto: SPEC-002)
    return ph == POM_SHORT_BREAK || ph == POM_LONG_BREAK ? CCX_OK : CCX_ACCENT;
}

static lv_obj_t *make_arc(lv_obj_t *parent, int size, int width)
{
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_set_size(a, size, size);
    lv_obj_center(a);
    lv_arc_set_rotation(a, 270);  // empieza arriba
    lv_arc_set_bg_angles(a, 0, 360);
    lv_arc_set_range(a, 0, ARC_STEPS);
    lv_arc_set_value(a, 0);
    lv_obj_remove_style(a, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(a, false, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(a, false, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, CCX_SURFACE_ALT, LV_PART_MAIN);
    lv_obj_set_style_pad_all(a, 0, 0);
    return a;
}

static void fmt_mmss(char *out, size_t n, uint32_t ms)
{
    uint32_t s = (ms + 999) / 1000;  // redondeo hacia arriba: «25:00» al empezar, «00:01» el último segundo
    snprintf(out, n, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

// --- notificaciones guardadas (REQ-POM-15) ---

bool ui_pomodoro_hold_notify(uint32_t seq, int prio)
{
    if (!pom_focus(&s_pom) || prio != NOTIFY_PRIO_INFO) {
        return false;
    }
    if (s_n_held < HELD_MAX) {
        s_held[s_n_held++] = seq;
    } else {
        s_held[HELD_MAX - 1] = seq;
    }
    ESP_LOGI(TAG, "info notification held until the break");
    return true;
}

bool ui_pomodoro_quiet(void)
{
    return pom_focus(&s_pom);  // los avisos, con banner pero sin tono (REQ-POM-15)
}

static void release_held(void)
{
    // Al acabar el trabajo se enseña la última guardada (el contador de no leídas ya muestra el resto)
    for (int i = s_n_held - 1; i >= 0; i--) {
        notify_item_t it;
        bool tone;
        if (notify_get(s_held[i], &it) && !it.read && ui_presence_notify(it.prio, &tone)) {
            ui_banner_show(s_held[i]);
            break;
        }
    }
    s_n_held = 0;
}

// --- reacciones a los eventos (REQ-POM-12, REQ-POM-13, REQ-POM-16) ---

static void save_today(void)
{
    pomodoro_today_save(s_pom.today, s_pom.day);
}

static void wake_and_show(void)
{
    if (ui_presence_is_off()) {
        ui_presence_event(PRES_CAUSE_POMODORO);  // enciende y va a la cara
        ui_show_tile(s_tile);
        s_return_at = lv_tick_get() + SHOW_AFTER_WAKE_MS;
    } else {
        ui_presence_event(PRES_CAUSE_POMODORO);
    }
}

static void play(sound_id_t id)
{
    if (s_cfg.sound) {
        sound_play(id);
    }
}

static void on_event(pom_event_t ev, pom_phase_t was)
{
    if (ev == POM_EV_NONE) {
        return;
    }
    ESP_LOGI(TAG, "%s -> %s (%d/%d, today %d)", pom_event_name(ev), pom_phase_name(s_pom.phase), s_pom.index,
             s_pom.cycle, s_pom.today);
    switch (ev) {
    case POM_EV_WORK_DONE:
    case POM_EV_CYCLE_DONE:
        save_today();
        wake_and_show();
        ui_face_focus(false);
        ui_face_set(FACE_HAPPY, 3000);
        play(ev == POM_EV_CYCLE_DONE ? SOUND_POM_CYCLE : SOUND_POM_DONE);
        release_held();
        if (ev == POM_EV_CYCLE_DONE) {
            char d[48];
            snprintf(d, sizeof(d), "%d pomodoros. Take a long break.", s_pom.cycle);
            notify_post("pomodoro", NULL, NOTIFY_PRIO_INFO, "Cycle complete", d, 0);
        }
        break;
    case POM_EV_BREAK_DONE:
        wake_and_show();
        ui_face_set(FACE_SURPRISED, 1000);
        play(SOUND_POM_BACK);
        break;
    case POM_EV_STOPPED:
    case POM_EV_ABANDONED:
    case POM_EV_SKIPPED:
        if (was == POM_WORK) {
            release_held();
        }
        break;
    default:
        break;
    }
}

// --- dibujo ---

static void show(lv_obj_t *o, bool v)
{
    if (v) {
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}

static void redraw_static(void)
{
    // Lo que solo cambia con un evento o una orden: fase, puntos, ayuda, contador y colores
    const pom_t *p = &s_pom;
    const char *ph = p->phase == POM_WORK ? "Focus" : p->phase == POM_SHORT_BREAK ? "Short break"
                     : p->phase == POM_LONG_BREAK ? "Long break" : "Ready?";
    lv_label_set_text(s_phase, p->paused ? "Paused" : ph);
    lv_obj_set_style_text_color(s_phase, p->phase == POM_WORK ? CCX_ACCENT : CCX_TEXT_2, 0);
    lv_label_set_text(s_hint, p->phase == POM_IDLE ? "Tap to start" : p->paused ? "Tap to resume" : "Hold for skip / stop");
    lv_label_set_text_fmt(s_today, "Today: %d", p->today);
    lv_color_t c = phase_color(p->phase);
    lv_obj_set_style_arc_color(s_ring, c, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_thin, c, LV_PART_INDICATOR);
    for (int i = 0; i < MAX_DOTS; i++) {
        show(s_dots[i], i < p->cycle);
        // Hechos del ciclo en naranja; el actual con borde naranja; los que faltan, apagados
        int done = p->phase == POM_WORK || p->phase == POM_IDLE ? p->index - 1 : p->index;
        bool filled = i < done;
        bool current = i == p->index - 1 && p->phase == POM_WORK;
        lv_obj_set_style_bg_color(s_dots[i], filled ? CCX_ACCENT : CCX_SURFACE_ALT, 0);
        lv_obj_set_style_border_color(s_dots[i], current ? CCX_ACCENT : CCX_BORDER, 0);
        lv_obj_set_style_border_width(s_dots[i], current ? 3 : 1, 0);
    }
    s_last_ring = s_last_thin = -1;
    s_last_time[0] = 0;
}

static void redraw_dynamic(uint32_t now)
{
    const pom_t *p = &s_pom;
    char t[16];
    fmt_mmss(t, sizeof(t), p->phase == POM_IDLE ? p->dur[POM_WORK] : pom_remaining(p, now));
    if (strcmp(t, s_last_time)) {
        strcpy(s_last_time, t);
        lv_label_set_text(s_time, t);
    }
    // En pausa, el tiempo parpadea despacio (REQ-POM-09)
    lv_obj_set_style_opa(s_time, p->paused && (now / 600) % 2 ? LV_OPA_30 : LV_OPA_COVER, 0);

    int v = (int)(pom_fraction_left(p, now) * ARC_STEPS + 0.5f);
    bool on_tile = ui_main_tile_is(s_tile);
    if (on_tile && v != s_last_ring) {
        s_last_ring = v;
        lv_arc_set_value(s_ring, v);
    }
    // REQ-POM-10: anillo fino fuera de la pantalla Pomodoro mientras haya uno en curso
    bool thin = p->phase != POM_IDLE && !on_tile;
    show(s_thin, thin);
    if (thin && v != s_last_thin) {
        s_last_thin = v;
        lv_arc_set_value(s_thin, v);
    }
}

static void sync_face(void)
{
    bool f = pom_focus(&s_pom);
    if (f != s_focus_shown) {
        s_focus_shown = f;
        ui_face_focus(f);
    }
}

static void after_command(pom_event_t ev, pom_phase_t was)
{
    on_event(ev, was);
    sync_face();
    redraw_static();
    redraw_dynamic(lv_tick_get());
}

// --- controles (REQ-POM-09) ---

static void menu_close(void)
{
    show(s_menu, false);
}

static void tile_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED) {
        pom_phase_t was = s_pom.phase;
        after_command(pom_toggle(&s_pom, lv_tick_get()), was);
    } else if (code == LV_EVENT_LONG_PRESSED && s_pom.phase != POM_IDLE) {
        lv_indev_wait_release(lv_indev_active());
        show(s_menu, true);
    }
}

static void menu_cb(lv_event_t *e)
{
    int what = (int)(intptr_t)lv_event_get_user_data(e);
    pom_phase_t was = s_pom.phase;
    menu_close();
    if (what == 1) {
        after_command(pom_skip(&s_pom, lv_tick_get()), was);
    } else if (what == 2) {
        after_command(pom_stop(&s_pom), was);
    }
}

static void menu_bg_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) == lv_event_get_current_target(e)) {
        menu_close();  // toque fuera de los botones
    }
}

// --- API ---

void ui_pomodoro_create(lv_obj_t *tile)
{
    s_tile = tile;
    pomodoro_cfg_load(&s_cfg);
    pom_init(&s_pom, &s_cfg);
    int32_t day;
    pomodoro_today_load(&s_pom.today, &day);
    s_pom.day = day;  // REQ-POM-18: el contador sobrevive al reinicio; el temporizador vuelve a parado

    s_ring = make_arc(tile, FACE_SIZE - 20, RING_W);
    s_phase = ui_label(tile, &ccx_font_body, CCX_TEXT_2, "");
    lv_obj_align(s_phase, LV_ALIGN_CENTER, 0, -104);
    s_time = ui_label(tile, &ccx_font_clock, CCX_TEXT, "");
    lv_obj_align(s_time, LV_ALIGN_CENTER, 0, -18);

    s_dots_box = lv_obj_create(tile);
    lv_obj_remove_style_all(s_dots_box);
    lv_obj_set_size(s_dots_box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s_dots_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_dots_box, 12, 0);
    lv_obj_remove_flag(s_dots_box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(s_dots_box, LV_ALIGN_CENTER, 0, 66);
    for (int i = 0; i < MAX_DOTS; i++) {
        lv_obj_t *d = lv_obj_create(s_dots_box);
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, 16, 16);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_border_opa(d, LV_OPA_COVER, 0);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
        s_dots[i] = d;
    }
    s_hint = ui_label(tile, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align(s_hint, LV_ALIGN_CENTER, 0, 108);
    s_today = ui_label(tile, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align(s_today, LV_ALIGN_CENTER, 0, 142);

    lv_obj_add_event_cb(tile, tile_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(tile, tile_cb, LV_EVENT_LONG_PRESSED, NULL);

    // Menú de la pulsación larga: Skip y Stop sobre un fondo que tapa la pantalla
    s_menu = lv_obj_create(tile);
    lv_obj_remove_style_all(s_menu);
    lv_obj_set_size(s_menu, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_menu, CCX_BG, 0);
    lv_obj_set_style_bg_opa(s_menu, LV_OPA_90, 0);
    lv_obj_add_flag(s_menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_menu, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(s_menu, menu_bg_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *skip = ui_button(s_menu, "Skip phase", true, menu_cb, (void *)1);
    lv_obj_align(skip, LV_ALIGN_CENTER, 0, -40);
    lv_obj_t *stop = ui_button(s_menu, "Stop", false, menu_cb, (void *)2);
    lv_obj_align(stop, LV_ALIGN_CENTER, 0, 40);
    show(s_menu, false);

    // REQ-POM-10: anillo fino en la capa superior, sin pista, sin tocar nada
    s_thin = make_arc(lv_layer_top(), FACE_SIZE - 4, THIN_W);
    lv_obj_set_style_arc_opa(s_thin, LV_OPA_TRANSP, LV_PART_MAIN);
    show(s_thin, false);

    redraw_static();
    redraw_dynamic(lv_tick_get());
    ESP_LOGI(TAG, "%d/%d/%d min, cycle %d, sound %s, today %d", s_cfg.work_min, s_cfg.short_min, s_cfg.long_min,
             s_cfg.cycle, s_cfg.sound ? "on" : "off", s_pom.today);
}

void ui_pomodoro_tick(void)
{
    uint32_t now = lv_tick_get();
    if (pom_day(&s_pom, today_key())) {
        save_today();
        redraw_static();
    }
    pom_phase_t was = s_pom.phase;
    pom_event_t ev = pom_tick(&s_pom, now);
    if (ev != POM_EV_NONE) {
        after_command(ev, was);
    }
    sync_face();
    if (s_return_at && (int32_t)(now - s_return_at) >= 0) {
        s_return_at = 0;
        if (ui_main_tile_is(s_tile) && lv_display_get_inactive_time(NULL) >= SHOW_AFTER_WAKE_MS) {
            ui_goto_face();
        }
    }
    if (!ui_main_tile_is(s_tile)) {
        menu_close();
    }
    redraw_dynamic(now);
}

bool ui_pomodoro_keep_screen(void)
{
    return ui_main_tile_is(s_tile) && s_pom.phase != POM_IDLE;  // SPEC-008, REQ-NAV-02
}

bool ui_pomodoro_focus(void)
{
    return pom_focus(&s_pom);
}

// --- consola (REQ-POM-19), con el lock tomado ---

bool ui_pomodoro_command(const char *cmd)
{
    uint32_t now = lv_tick_get();
    pom_phase_t was = s_pom.phase;
    pom_event_t ev = POM_EV_NONE;
    if (!strcmp(cmd, "start")) {
        ev = pom_start(&s_pom, now);
    } else if (!strcmp(cmd, "pause")) {
        pom_pause(&s_pom, now);
    } else if (!strcmp(cmd, "resume")) {
        pom_resume(&s_pom, now);
    } else if (!strcmp(cmd, "stop")) {
        ev = pom_stop(&s_pom);
    } else if (!strcmp(cmd, "skip")) {
        ev = pom_skip(&s_pom, now);
    } else {
        return false;
    }
    after_command(ev, was);
    return true;
}

bool ui_pomodoro_set(const char *key, const char *value)
{
    pom_cfg_t c = s_cfg;
    if (!pom_cfg_set(&c, key, value)) {
        return false;
    }
    s_cfg = c;
    pomodoro_cfg_save(&s_cfg);
    if (!s_test) {
        pom_apply_cfg(&s_pom, &s_cfg);
    }
    redraw_static();
    return true;
}

void ui_pomodoro_test(uint32_t work_s, uint32_t short_s, uint32_t long_s, int cycle)
{
    s_test = work_s > 0;
    if (s_test) {
        pom_set_durations(&s_pom, work_s * 1000, short_s * 1000, long_s * 1000, cycle > 0 ? cycle : s_cfg.cycle);
    } else {
        pom_apply_cfg(&s_pom, &s_cfg);
    }
    redraw_static();
}

void ui_pomodoro_status(void)
{
    uint32_t now = lv_tick_get();
    char t[16];
    fmt_mmss(t, sizeof(t), pom_remaining(&s_pom, now));
    printf("pomodoro: %s%s, %s left, %d/%d in cycle, today %d%s\n", pom_phase_name(s_pom.phase),
           s_pom.paused ? " (paused)" : "", t, s_pom.index, s_pom.cycle, s_pom.today, s_test ? " (test times)" : "");
    printf("settings: work %d min, short %d min, long %d min, cycle %d, sound %s; held notifications %d\n",
           s_cfg.work_min, s_cfg.short_min, s_cfg.long_min, s_cfg.cycle, s_cfg.sound ? "on" : "off", s_n_held);
}
