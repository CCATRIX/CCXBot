// CCXBot · presencia: apagado por inactividad, modo noche y despertar (SPEC-005, REQ-PRE-01..12)
// Todo corre en la tarea de LVGL (temporizador central de ui.c), así el brillo y el apagado del panel nunca se
// cruzan con un envío a la pantalla (lección de esp32-s3-weather). La decisión es de components/presence.
#include <stdatomic.h>
#include <time.h>

#include "bsp/esp-bsp.h"
#include "clock.h"
#include "display_orient.h"
#include "esp_log.h"
#include "mic.h"
#include "motion.h"
#include "net.h"
#include "presence.h"
#include "settings.h"
#include "ui.h"
#include "ui_priv.h"

#define FLOOR_SAVE_MS (30 * 60 * 1000)  // REQ-PRE-10
#define NIGHT_OFF_MS  (2 * 60 * 1000)   // REQ-PRE-08

static const char *TAG = "presence";

static pres_cfg_t s_cfg;
static pres_sm_t s_sm;
static float s_floor_initial;
static float s_floor_saved;
static uint32_t s_floor_save_t;
static lv_obj_t *s_shield;           // capa transparente que se traga el toque que despierta (REQ-PRE-03)
static uint32_t s_last_inactive;
static bool s_test;
static uint32_t s_test_off_ms;
static atomic_int s_req_screen = -1;  // consola: 0 apagar, 1 encender
static volatile bool s_night;
static volatile uint32_t s_idle_ms;
static volatile uint32_t s_touch_idle;  // SPEC-008, para la consola
static volatile bool s_on_face, s_exempt;

extern volatile uint32_t g_render_count;

static uint32_t day_off_ms(void)
{
    return s_test ? s_test_off_ms : ui_face_sleepy_ms() + (uint32_t)s_cfg.off_min * 60 * 1000;
}

static void apply_cfg(void)
{
    s_sm.cfg.enabled = s_cfg.enabled;
    s_sm.cfg.day_off_ms = day_off_ms();
    s_sm.cfg.night_off_ms = NIGHT_OFF_MS;
    mic_set_params(s_cfg.margin_db, s_cfg.wake_ms);
    motion_set_move_mg(s_cfg.motion_mg);
}

static bool night_now(void)
{
    if (!s_cfg.night || !clock_valid()) {
        return false;  // REQ-PRE-09: sin hora válida no hay franja nocturna
    }
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    return pres_in_night(s_cfg.night_from, s_cfg.night_to, lt.tm_hour * 60 + lt.tm_min);
}

// --- encender y apagar (REQ-PRE-02, REQ-PRE-03) ---

static void shield_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        ui_presence_event(PRES_CAUSE_TOUCH);
    } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && !s_sm.off) {
        // Se quita al soltar: el toque que despierta no desliza ni pulsa nada
        lv_obj_delete_async(s_shield);
        s_shield = NULL;
    }
}

static void shield_create(void)
{
    if (s_shield) {
        return;
    }
    s_shield = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_shield);
    lv_obj_set_size(s_shield, LV_PCT(100), LV_PCT(100));
    lv_obj_add_flag(s_shield, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_shield, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(s_shield, shield_cb, LV_EVENT_ALL, NULL);
}

static void screen_off(void)
{
    bsp_display_brightness_set(0);
    display_panel_on(false);
    lv_display_enable_invalidation(NULL, false);  // nada se redibuja ni se envía al panel (AC-PRE-07)
    shield_create();
    ESP_LOGI(TAG, "screen off (%s), renders=%lu", pres_cause_name(s_sm.cause), (unsigned long)g_render_count);
}

static void screen_on(void)
{
    pres_cause_t cause = s_sm.cause;
    if (cause != PRES_CAUSE_TOUCH && s_shield) {
        lv_obj_delete(s_shield);  // sin dedo en la pantalla: no hace falta esperar a que se suelte
        s_shield = NULL;
    }
    lv_display_enable_invalidation(NULL, true);
    ui_goto_face();  // REQ-PRE-03: siempre a la cara
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    ui_face_wake();
    lv_refr_now(NULL);  // primer fotograma antes de encender la imagen
    display_panel_on(true);
    bsp_display_brightness_set(settings_get().brightness);
    ESP_LOGI(TAG, "screen on (%s)", pres_cause_name(cause));
}

static void apply(pres_change_t ch)
{
    if (ch == PRES_TURN_OFF) {
        screen_off();
    } else if (ch == PRES_TURN_ON) {
        screen_on();
    }
}

// --- API (tarea de LVGL o con el lock tomado) ---

void ui_presence_init(void)
{
    presence_cfg_load(&s_cfg, &s_floor_initial);
    s_floor_saved = s_floor_initial;
    uint32_t now = lv_tick_get();
    s_floor_save_t = now;
    pres_sm_cfg_t c = {.enabled = s_cfg.enabled, .day_off_ms = day_off_ms(), .night_off_ms = NIGHT_OFF_MS};
    pres_sm_init(&s_sm, &c, now);
    s_last_inactive = lv_display_get_inactive_time(NULL);
    motion_set_move_mg(s_cfg.motion_mg);
    ESP_LOGI(TAG, "off after %lu s idle, night %s %02d:%02d-%02d:%02d, margin %d dB, wake %d ms, motion %d mg",
             (unsigned long)(c.day_off_ms / 1000), s_cfg.night ? "on" : "off", s_cfg.night_from / 60,
             s_cfg.night_from % 60, s_cfg.night_to / 60, s_cfg.night_to % 60, s_cfg.margin_db, s_cfg.wake_ms,
             s_cfg.motion_mg);
}

esp_err_t ui_presence_start_mic(void)
{
    return mic_start(s_floor_initial, s_cfg.margin_db, s_cfg.wake_ms);
}

void ui_presence_event(pres_cause_t cause)
{
    // REQ-PRE-03: también saca a la cara de sleepy. El sonido, solo si la pantalla está apagada (REQ-PRE-04b) y
    // fuera de la noche (REQ-PRE-04c)
    if (cause == PRES_CAUSE_MOTION || (cause == PRES_CAUSE_SOUND && s_sm.off && !s_sm.was_night)) {
        ui_face_interaction();
    }
    apply(pres_sm_presence(&s_sm, cause, lv_tick_get()));
}

bool ui_presence_button(void)
{
    bool was_off = s_sm.off;
    ui_presence_event(PRES_CAUSE_BUTTON);
    return was_off;  // el botón que despierta no hace nada más
}

bool ui_presence_notify(int prio, bool *sound)
{
    bool night = s_night;
    *sound = pres_notify_sounds(prio, night);
    if (!pres_notify_shows(prio, night)) {
        ESP_LOGI(TAG, "night: notification (prio %d) kept quiet", prio);
        return false;
    }
    ui_presence_event(PRES_CAUSE_NOTIFY);
    return true;
}

bool ui_presence_is_off(void)
{
    return s_sm.off;
}

bool ui_presence_night(void)
{
    return s_night;
}

void ui_presence_tick(void)
{
    uint32_t now = lv_tick_get();
    int req = atomic_exchange(&s_req_screen, -1);
    if (req >= 0) {
        apply(pres_sm_force(&s_sm, req == 1, now));
    }

    // Toque en cualquier pantalla (con la pantalla encendida; apagada, lo atiende la capa)
    uint32_t inactive = lv_display_get_inactive_time(NULL);
    if (inactive < s_last_inactive) {
        ui_presence_event(PRES_CAUSE_TOUCH);
    }
    s_last_inactive = inactive;

    if (mic_pop_sustained()) {
        ui_presence_event(PRES_CAUSE_SOUND);
    }
    if (motion_pop_moved()) {
        ui_presence_event(PRES_CAUSE_MOTION);
    }

    s_sm.cfg.day_off_ms = day_off_ms();
    s_night = night_now();
    now = lv_tick_get();  // los eventos de arriba pueden haber apuntado una presencia posterior al primer `now`
    if (ui_pomodoro_focus() && !s_sm.off) {
        s_sm.last_presence = now;  // REQ-POM-14: con un pomodoro de trabajo en marcha no se apaga por inactividad
    }
    apply(pres_sm_tick(&s_sm, now, s_night));
    int32_t idle = (int32_t)(now - s_sm.last_presence);
    s_idle_ms = idle > 0 ? (uint32_t)idle : 0;

    // SPEC-008: tras un rato sin tocar la pantalla, vuelta a la cara (con la pantalla encendida y fuera de la cara)
    net_status_t ns;
    net_status(&ns);
    s_exempt = ns.setup_active || ui_pomodoro_keep_screen();
    s_on_face = ui_on_face();
    s_touch_idle = lv_display_get_inactive_time(NULL);
    if (!s_sm.off && !s_on_face) {
        if (pres_nav_return(s_touch_idle, s_cfg.home_s, false, s_exempt)) {
            ESP_LOGI(TAG, "back to the face after %d s without touch", s_cfg.home_s);
            ui_return_to_face();
        }
    }

    // REQ-PRE-10: el fondo aprendido se guarda cada 30 min si cambió
    if (now - s_floor_save_t >= FLOOR_SAVE_MS) {
        s_floor_save_t = now;
        mic_stats_t ms;
        mic_stats(&ms);
        if (ms.ok && (ms.floor_db > s_floor_saved + 1 || ms.floor_db < s_floor_saved - 1)) {
            if (presence_floor_save(ms.floor_db) == ESP_OK) {
                s_floor_saved = ms.floor_db;
            }
        }
    }
}

// --- consola (REQ-PRE-11, REQ-PRE-12) ---

void ui_presence_request_screen(bool on)
{
    atomic_store(&s_req_screen, on ? 1 : 0);
}

void ui_presence_status(ui_presence_status_t *o)
{
    o->cfg = s_cfg;
    o->off = s_sm.off;
    o->night = s_night;
    o->idle_ms = s_idle_ms;
    o->off_after_ms = s_sm.cfg.day_off_ms;
    o->test = s_test;
    o->cause = s_sm.cause;
    o->offs = s_sm.offs;
    o->wakes = s_sm.wakes;
    o->renders = g_render_count;
    o->touch_idle_ms = s_touch_idle;
    o->on_face = s_on_face;
    o->nav_exempt = s_exempt;
}

bool ui_presence_set(const char *key, const char *value)
{
    pres_cfg_t c = s_cfg;
    if (!pres_cfg_set(&c, key, value)) {
        return false;
    }
    s_cfg = c;
    presence_cfg_save(&s_cfg);
    apply_cfg();
    return true;
}

void ui_presence_test(uint32_t sleepy_s, uint32_t off_s)
{
    if (!sleepy_s && !off_s) {
        s_test = false;
        ui_face_idle_times(5 * 60, 15 * 60);  // REQ-CAR-09
    } else {
        s_test = true;
        s_test_off_ms = off_s * 1000;
        ui_face_idle_times(sleepy_s / 2, sleepy_s);
    }
    s_sm.last_presence = lv_tick_get();
    apply_cfg();
}
