// CCXBot · interfaz: arranque, navegación y temporizador central (REQ-SIS-08, REQ-SIS-12, REQ-SIS-13, REQ-SIS-15)
#include "ui.h"

#include <stdatomic.h>
#include <time.h>
#include "clock.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "notify.h"
#include "sound.h"
#include "theme.h"
#include "ui_priv.h"

#define TICK_MS 200

static const char *TAG = "ui";

lv_obj_t *g_scr_main;
static lv_obj_t *s_tileview;
static lv_obj_t *s_tile_status;
static lv_obj_t *s_tile_home;   // reloj (pantalla de inicio de la SPEC-003)
static lv_obj_t *s_tile_face;   // cara: inicio desde la SPEC-004 (REQ-CAR-05)
static lv_obj_t *s_tile_pomo;   // pomodoro (REQ-POM-07)
static lv_obj_t *s_tile_wx_now; // clima: Ahora y Días (REQ-CLI-08)
static lv_obj_t *s_tile_wx_days;
volatile uint32_t g_render_count;  // fotogramas dibujados (medidas de fps)
static atomic_bool s_req_home;
static atomic_bool s_req_swipe;
static atomic_int s_req_tile = -1;  // pantalla de la fila pedida por la consola (REQ-CLI-13)
static atomic_bool s_req_snap;      // captura pedida por la consola: se dibuja en la tarea de LVGL (REQ-CLI-13)
static lv_draw_buf_t *volatile s_snap;
static uint32_t s_notify_ver;

// Medida de fps del deslizamiento (REQ-SIS-12, AC-SIS-08)
static bool s_measuring;
static uint32_t s_frames;
static uint32_t s_t0;

// --- utilidades ---

lv_obj_t *ui_screen_new(void)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, CCX_BG, 0);  // REQ-VIS-02
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(scr, CCX_TEXT, 0);
    lv_obj_set_style_text_font(scr, &ccx_font_body, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *txt)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, txt ? txt : "");
    return l;
}

lv_obj_t *ui_button(lv_obj_t *parent, const char *txt, bool primary, lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_radius(b, 22, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, primary ? CCX_ACCENT : CCX_SURFACE_ALT, 0);
    lv_obj_set_style_bg_color(b, primary ? CCX_ACCENT_DEEP : CCX_BORDER, LV_STATE_PRESSED);
    lv_obj_set_style_pad_hor(b, 22, 0);
    lv_obj_set_style_pad_ver(b, 10, 0);
    // Texto negro sobre naranja (8,56:1) o blanco sobre navy-900 (13,45:1): SPEC-002
    lv_obj_t *l = ui_label(b, &ccx_font_body, primary ? CCX_BG : CCX_TEXT, txt);
    lv_obj_center(l);
    if (cb) {
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    }
    return b;
}

void ui_load(lv_obj_t *scr, lv_screen_load_anim_t anim)
{
    if (lv_screen_active() != scr) {
        lv_screen_load_anim(scr, anim, 220, 0, false);
    }
}

void ui_show_main(lv_screen_load_anim_t anim)
{
    ui_load(g_scr_main, anim);
}

void ui_format_time(char *out, size_t size, int64_t t, const char *fmt)
{
    if (t <= 0 || !clock_valid()) {
        snprintf(out, size, "--:--");
        return;
    }
    time_t tt = (time_t)t;
    struct tm lt;
    localtime_r(&tt, &lt);
    strftime(out, size, fmt, &lt);
}

void ui_request_home(void)
{
    atomic_store(&s_req_home, true);
}

void ui_request_swipe(void)
{
    atomic_store(&s_req_swipe, true);
}

void ui_request_tile(int col)
{
    atomic_store(&s_req_tile, col);
}

lv_draw_buf_t *ui_snapshot_take(uint32_t timeout_ms)
{
    s_snap = NULL;
    atomic_store(&s_req_snap, true);
    for (uint32_t t = 0; t < timeout_ms && !s_snap; t += 20) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    atomic_store(&s_req_snap, false);
    return s_snap;
}

// --- navegación ---

static void go_home(void)
{
    // REQ-SIS-15: BOOT vuelve a Inicio desde cualquier pantalla. Si la configuración de red estaba abierta con una
    // red ya guardada, se cierra (REQ-SIS-17); sin red guardada, ui_setup_sync la vuelve a mostrar.
    net_status_t ns;
    net_status(&ns);
    if (ns.setup_active && !ns.setup_first_time) {
        net_setup_stop();
    }
    lv_tileview_set_tile(s_tileview, s_tile_face, LV_ANIM_OFF);
    ui_show_main(LV_SCR_LOAD_ANIM_FADE_IN);
}

bool ui_main_tile_is(lv_obj_t *tile)
{
    return lv_screen_active() == g_scr_main && lv_tileview_get_tile_active(s_tileview) == tile;
}

void ui_show_tile(lv_obj_t *tile)
{
    lv_tileview_set_tile(s_tileview, tile, LV_ANIM_OFF);
    ui_show_main(LV_SCR_LOAD_ANIM_NONE);
}

bool ui_on_face(void)
{
    return ui_main_tile_is(s_tile_face);
}

void ui_return_to_face(void)
{
    // SPEC-008: desde la fila, deslizando; desde otra pantalla (Ajustes, notificaciones), fundido.
    // No cuenta como presencia (REQ-NAV-04).
    if (lv_screen_active() == g_scr_main) {
        lv_tileview_set_tile(s_tileview, s_tile_face, LV_ANIM_ON);
    } else {
        lv_tileview_set_tile(s_tileview, s_tile_face, LV_ANIM_OFF);
        ui_show_main(LV_SCR_LOAD_ANIM_FADE_IN);
    }
}

void ui_goto_face(void)
{
    lv_tileview_set_tile(s_tileview, s_tile_face, LV_ANIM_OFF);
    ui_show_main(LV_SCR_LOAD_ANIM_NONE);
}

static void render_ready_cb(lv_event_t *e)
{
    g_render_count++;
    if (s_measuring) {
        s_frames++;
    }
}

static void tileview_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCROLL_BEGIN) {
        s_measuring = true;
        s_frames = 0;
        s_t0 = lv_tick_get();
    } else if (code == LV_EVENT_SCROLL_END && s_measuring) {
        s_measuring = false;
        uint32_t dt = lv_tick_elaps(s_t0);
        if (dt > 0 && s_frames > 1) {
            // AC-SIS-08: fps del deslizamiento entre pantallas, medido en la placa.
            ESP_LOGI(TAG, "swipe: %lu frames in %lu ms = %lu fps", (unsigned long)s_frames, (unsigned long)dt,
                     (unsigned long)(s_frames * 1000 / dt));
        }
    }
}

// --- temporizador central (contexto de LVGL, con el lock tomado) ---

static void tick_cb(lv_timer_t *t)
{
    // SPEC-005: primero la presencia, que puede encender o apagar la pantalla
    ui_presence_tick();
    if (atomic_exchange(&s_req_home, false) && !ui_presence_button()) {
        go_home();  // el BOOT que despierta la pantalla no hace nada más (REQ-PRE-03)
    }
    if (atomic_exchange(&s_req_swipe, false) && lv_screen_active() == g_scr_main) {
        lv_obj_t *to = lv_tileview_get_tile_active(s_tileview) == s_tile_face ? s_tile_status : s_tile_face;
        lv_tileview_set_tile(s_tileview, to, LV_ANIM_ON);
    }
    if (atomic_exchange(&s_req_snap, false)) {
        s_snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    }
    int col = atomic_exchange(&s_req_tile, -1);
    if (col >= 0 && col <= 5 && lv_screen_active() == g_scr_main) {
        lv_tileview_set_tile_by_index(s_tileview, (uint32_t)col, 0, LV_ANIM_OFF);
    }
    ui_setup_sync();

    // REQ-SIS-33: notificaciones nuevas → banner y sonido de su prioridad.
    uint32_t seq;
    while (notify_pop_alert(&seq)) {
        notify_item_t it;
        bool tone;
        // REQ-PRE-07, REQ-PRE-08: despierta la pantalla; de noche, la de información espera en silencio
        if (!notify_get(seq, &it) || ui_pomodoro_hold_notify(seq, it.prio)) {
            continue;  // REQ-POM-15: la de información espera al descanso
        }
        if (ui_presence_notify(it.prio, &tone)) {
            ui_banner_show(seq);
            ui_face_alert(&it);
            if (tone && (it.prio == NOTIFY_PRIO_URGENT || !ui_pomodoro_quiet())) {
                sound_play(it.prio == NOTIFY_PRIO_URGENT ? SOUND_URGENT
                           : it.prio == NOTIFY_PRIO_WARNING ? SOUND_WARNING : SOUND_INFO);
            }
        }
    }
    uint32_t v = notify_version();
    if (v != s_notify_ver) {
        s_notify_ver = v;
        ui_home_notify_changed();
        ui_face_notify_changed();
        ui_notify_changed();
    }

    ui_pomodoro_tick();
    ui_home_tick();
    ui_weather_tick();
    if (lv_tileview_get_tile_active(s_tileview) == s_tile_status && lv_screen_active() == g_scr_main) {
        ui_status_tick();
    }
    ui_settings_tick();
}

void ui_init(void)
{
    g_scr_main = ui_screen_new();

    // REQ-SIS-08: fila Estado ↔ Inicio con lv_tileview (sigue al dedo y se asienta en la más cercana, REQ-SIS-12).
    s_tileview = lv_tileview_create(g_scr_main);
    lv_obj_set_style_bg_color(s_tileview, CCX_BG, 0);
    lv_obj_set_scrollbar_mode(s_tileview, LV_SCROLLBAR_MODE_OFF);
    // REQ-CAR-05, REQ-POM-07 y REQ-CLI-08: Estado | Cara (inicio) | Pomodoro | Reloj | Ahora | Días
    s_tile_status = lv_tileview_add_tile(s_tileview, 0, 0, LV_DIR_RIGHT);
    s_tile_face = lv_tileview_add_tile(s_tileview, 1, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
    s_tile_pomo = lv_tileview_add_tile(s_tileview, 2, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
    s_tile_home = lv_tileview_add_tile(s_tileview, 3, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
    s_tile_wx_now = lv_tileview_add_tile(s_tileview, 4, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
    s_tile_wx_days = lv_tileview_add_tile(s_tileview, 5, 0, LV_DIR_LEFT);
    lv_obj_add_event_cb(s_tileview, tileview_cb, LV_EVENT_SCROLL_BEGIN, NULL);
    lv_obj_add_event_cb(s_tileview, tileview_cb, LV_EVENT_SCROLL_END, NULL);
    lv_display_add_event_cb(lv_display_get_default(), render_ready_cb, LV_EVENT_RENDER_READY, NULL);

    ui_status_create(s_tile_status);
    ui_home_create(s_tile_home);
    ui_home_gestures(s_tile_face);  // pulsación larga → Ajustes; deslizar desde arriba → notificaciones
    ui_face_create(s_tile_face);
    ui_weather_create(s_tile_wx_now, s_tile_wx_days);
    ui_pomodoro_create(s_tile_pomo);
    lv_tileview_set_tile(s_tileview, s_tile_face, LV_ANIM_OFF);
    ui_presence_init();

    lv_screen_load(g_scr_main);
    s_notify_ver = notify_version() - 1;  // fuerza el primer dibujo del contador
    lv_timer_create(tick_cb, TICK_MS, NULL);
    ESP_LOGI(TAG, "ready");
}
