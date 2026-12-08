// CCXBot · la cara: dibujo y animación con LVGL (SPEC-004)
// El comportamiento lo decide components/face (face_brain); la geometría, components/face (face_geom). Aquí solo se
// traduce esa geometría a objetos de LVGL y se anima redibujando únicamente la zona de los ojos (REQ-CAR-17).
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_random.h"
#include "ui.h"
#include "face_anim.h"
#include "face_brain.h"
#include "face_geom.h"
#include "face_tilt.h"
#include "motion.h"
#include "notify.h"
#include "sound.h"
#include "settings.h"
#include "theme.h"
#include "ui_priv.h"
#include "config.h"

#define FRAME_MS        25      // 40 Hz de animación como máximo (REQ-CAR-17 pide ≥ 30)
#define SPIRAL_PX       140
#define SPIRAL_TURNS    2.6f
#define SPIRAL_STROKE   11.0f
#define SPIRAL_DEG_S    300     // velocidad de giro de la espiral
#define DIM_PERCENT     30      // REQ-CAR-16
#define BENCH_MS        3000

static const char *TAG = "face";

typedef struct {
    lv_obj_t *eye, *glint, *lid, *cut, *spiral;
    int sign;  // -1 izquierdo, +1 derecho
} eye_objs_t;

static lv_obj_t *s_tile;
static lv_obj_t *s_dot;
static eye_objs_t s_eyes[2];
static lv_draw_buf_t *s_spiral_buf[2];
static face_brain_t s_brain;
static face_geom_t s_cur;        // geometría que se ve ahora
static face_geom_t s_from;       // inicio de la transición
static face_expr_t s_target = FACE_NEUTRAL;
static uint32_t s_t0, s_dur;
static face_anim_t s_anim;       // pose de cada ojo (enmienda 1)
static bool s_blinking;          // transición en curso de parpadeo (sin rebote)
static int s_spiral_angle;       // décimas de grado
static bool s_dim;
static uint32_t s_last_inactive;
static uint32_t s_bench_until, s_bench_frames0;
static bool s_bench;
// Enmienda 3 (REQ-CAR-20..22): inclinación
static face_tilt_t s_tilt;
static bool s_tilt_on = true;
static face_tilt_map_t s_tilt_map = CCX_TILT_MAP;
static uint32_t s_tilt_last;

extern volatile uint32_t g_render_count;  // ui.c: fotogramas dibujados

// --- espiral generada en el arranque (REQ-CAR-14: nada de imágenes de terceros) ---

static lv_draw_buf_t *make_spiral(int dir)
{
    lv_draw_buf_t *db = lv_draw_buf_create(SPIRAL_PX, SPIRAL_PX, LV_COLOR_FORMAT_ARGB8888, 0);
    if (!db) {
        return NULL;
    }
    lv_draw_buf_clear(db, NULL);
    lv_color32_t c = lv_color_to_32(CCX_ACCENT, LV_OPA_COVER);
    const float r = SPIRAL_PX / 2.0f - SPIRAL_STROKE / 2 - 1, half = SPIRAL_STROKE / 2, ctr = SPIRAL_PX / 2.0f;
    const int steps = 900;
    for (int i = 0; i < steps; i++) {
        float th = (float)i / (steps - 1) * SPIRAL_TURNS * 2 * (float)M_PI;
        float rr = r * i / (steps - 1);
        float px = ctr + rr * cosf(th * dir), py = ctr + rr * sinf(th * dir);
        for (int y = (int)(py - half - 1); y <= (int)(py + half + 1); y++) {
            for (int x = (int)(px - half - 1); x <= (int)(px + half + 1); x++) {
                if (x < 0 || y < 0 || x >= SPIRAL_PX || y >= SPIRAL_PX) {
                    continue;
                }
                float d = sqrtf((x + 0.5f - px) * (x + 0.5f - px) + (y + 0.5f - py) * (y + 0.5f - py));
                float a = half + 0.5f - d;  // borde suavizado de 1 px
                if (a <= 0) {
                    continue;
                }
                uint8_t al = a >= 1 ? 255 : (uint8_t)(a * 255);
                lv_color32_t *p = (lv_color32_t *)lv_draw_buf_goto_xy(db, x, y);
                if (al > p->alpha) {
                    *p = c;
                    p->alpha = al;
                }
            }
        }
    }
    return db;
}

// --- objetos ---

static lv_obj_t *plain(lv_obj_t *parent, lv_color_t color)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_style_bg_color(o, color, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static void create_eye(eye_objs_t *e, int sign)
{
    e->sign = sign;
    e->eye = plain(s_tile, CCX_ACCENT);
    lv_obj_set_style_clip_corner(e->eye, true, 0);  // reflejo, párpado y corte recortados por el óvalo
    e->glint = plain(e->eye, CCX_TEXT);
    lv_obj_set_style_radius(e->glint, LV_RADIUS_CIRCLE, 0);
    e->lid = plain(e->eye, CCX_BG);
    e->cut = plain(e->eye, CCX_BG);
    lv_obj_set_style_radius(e->cut, LV_RADIUS_CIRCLE, 0);
    e->spiral = lv_image_create(s_tile);
    lv_obj_remove_flag(e->spiral, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(e->spiral, SPIRAL_PX, SPIRAL_PX);
    lv_image_set_pivot(e->spiral, SPIRAL_PX / 2, SPIRAL_PX / 2);
    lv_obj_add_flag(e->spiral, LV_OBJ_FLAG_HIDDEN);
}

static inline int ri(float v)
{
    return (int)lroundf(v);
}

static void apply_eye(eye_objs_t *o, const face_drawn_eye_t *d)
{
    float cx = d->cx, cy = d->cy;
    int w = ri(d->w), h = ri(d->h);
    lv_opa_t eye_opa = (lv_opa_t)ri((1 - d->spiral) * 255);

    if (eye_opa < 3) {
        lv_obj_add_flag(o->eye, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(o->eye, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(o->eye, ri(cx - w / 2.0f), ri(cy - h / 2.0f));
        lv_obj_set_size(o->eye, w, h);
        if (lv_obj_get_style_radius(o->eye, 0) != ri(d->radius)) {
            lv_obj_set_style_radius(o->eye, ri(d->radius), 0);
        }
        if (lv_obj_get_style_opa(o->eye, 0) != eye_opa) {
            lv_obj_set_style_opa(o->eye, eye_opa, 0);
        }

        // Reflejo blanco: hace de pupila con la mirada (REQ-CAR-08)
        int gd = ri(d->glint);
        if (gd < 2) {
            lv_obj_add_flag(o->glint, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(o->glint, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(o->glint, gd, gd);
            lv_obj_set_pos(o->glint, ri(w / 2.0f + d->glint_dx - gd / 2.0f), ri(h / 2.0f + d->glint_dy - gd / 2.0f));
        }

        // Párpado superior: rectángulo negro cuyo borde inferior pasa a lid·h, girado sobre su centro inferior
        if (d->lid < 0.01f) {
            lv_obj_add_flag(o->lid, LV_OBJ_FLAG_HIDDEN);
        } else {
            int lw = w + 80, lh = h + 40;
            lv_obj_remove_flag(o->lid, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(o->lid, lw, lh);
            lv_obj_set_pos(o->lid, -40, ri(d->lid * h) - lh);
            lv_obj_set_style_transform_pivot_x(o->lid, lw / 2, 0);
            lv_obj_set_style_transform_pivot_y(o->lid, lh, 0);
            int rot = ri(-d->lid_angle * 10);  // positivo = baja hacia el exterior (face_eye_mirror ya lo refleja)
            if (lv_obj_get_style_transform_rotation(o->lid, 0) != rot) {
                lv_obj_set_style_transform_rotation(o->lid, rot, 0);
            }
        }

        // Corte inferior en media luna (feliz)
        if (d->cut < 0.01f) {
            lv_obj_add_flag(o->cut, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(o->cut, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(o->cut, w + 8, ri(h * 1.1f));
            lv_obj_set_pos(o->cut, -4, ri(d->cut * h));
        }
    }

    // Espiral (mareado): entra con fundido y gira en sentidos opuestos
    lv_opa_t sp = (lv_opa_t)ri(d->spiral * 255);
    if (sp < 3 || !s_spiral_buf[o->sign > 0]) {
        lv_obj_add_flag(o->spiral, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(o->spiral, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(o->spiral, ri(cx - SPIRAL_PX / 2.0f), ri(cy - SPIRAL_PX / 2.0f));
        lv_image_set_rotation(o->spiral, o->sign * s_spiral_angle);
        if (lv_obj_get_style_opa(o->spiral, 0) != sp) {
            lv_obj_set_style_opa(o->spiral, sp, 0);
        }
    }
}

static void apply(const face_geom_t *g, const face_eye_pose_t pose[2], int shift_x, int shift_y)
{
    face_eye_t right;
    face_eye_mirror(&g->eye, &right);
    face_drawn_eye_t d;
    face_eye_compose(g, -1, &g->eye, &pose[0], shift_x, shift_y, &d);
    apply_eye(&s_eyes[0], &d);
    face_eye_compose(g, 1, &right, &pose[1], shift_x, shift_y, &d);
    apply_eye(&s_eyes[1], &d);
}

static float ease(float t)
{
    return t < 0.5f ? 2 * t * t : 1 - 2 * (1 - t) * (1 - t);  // entrada y salida suaves (parpadeo)
}

static float ease_back(float t)
{
    // Se pasa un poco y vuelve (enmienda 1): los cambios de expresión «rebotan» como en un dibujo animado
    const float c1 = 1.5f, c3 = c1 + 1;
    float u = t - 1;
    return 1 + c3 * u * u * u + c1 * u * u;
}

static bool visible(void)
{
    return !ui_presence_is_off() && lv_screen_active() == g_scr_main && lv_obj_get_parent(s_tile) &&
           lv_tileview_get_tile_active(lv_obj_get_parent(s_tile)) == s_tile;
}

static void set_dim(bool dim)
{
    if (dim == s_dim || ui_presence_is_off()) {
        return;  // apagada: el brillo lo lleva la presencia (REQ-PRE-02)
    }
    s_dim = dim;
    int b = settings_get().brightness;
    bsp_display_brightness_set(dim ? b * DIM_PERCENT / 100 : b);  // contexto de LVGL: lock tomado
    ESP_LOGI(TAG, "%s", dim ? "dim (sleepy)" : "brightness restored");
}

static void frame_cb(lv_timer_t *t)
{
    uint32_t now = lv_tick_get();

    // Cualquier toque en cualquier pantalla cuenta como actividad (REQ-CAR-09)
    uint32_t inactive = lv_display_get_inactive_time(NULL);
    if (inactive < s_last_inactive) {
        face_brain_event(&s_brain, FACE_EV_INTERACTION, now);
    }
    s_last_inactive = inactive;

    // Agitado (REQ-CAR-10, REQ-CAR-12): mareo con su sonido
    shake_event_t sh = motion_pop_event();
    if (sh == SHAKE_START) {
        face_brain_event(&s_brain, FACE_EV_SHAKE_START, now);
        sound_play(SOUND_DIZZY);
    } else if (sh == SHAKE_END) {
        face_brain_event(&s_brain, FACE_EV_SHAKE_END, now);
    }

    bool urgent = notify_unread() > 0 && notify_max_unread_prio() >= NOTIFY_PRIO_URGENT;
    face_out_t out;
    face_brain_tick(&s_brain, now, urgent, &out);

    // REQ-CAR-20..22: los ojos se deslizan hacia el lado que baja; con mareo no, y apagada no se calcula
    float tox = 0, toy = 0;
    if (!ui_presence_is_off()) {
        float acc[3];
        if (motion_get_accel(acc)) {
            float dt = s_tilt_last ? (now - s_tilt_last) / 1000.0f : FRAME_MS / 1000.0f;
            face_tilt_step(&s_tilt, dt, acc, &s_tilt_map, s_tilt_on && out.expr != FACE_DIZZY, &tox, &toy);
            out.gaze_x *= s_tilt.drift;
            out.gaze_y *= s_tilt.drift;
        }
        s_tilt_last = now;
    } else {
        face_tilt_init(&s_tilt);  // al encender, parte de la posición que tenga
        s_tilt_last = 0;
    }
    set_dim(out.dim);

    if (out.expr != s_target) {
        s_from = s_cur;
        s_target = out.expr;
        s_t0 = now;
        bool blink = out.expr == FACE_BLINK || s_from.eye.h < 20;  // cerrar y abrir del parpadeo, rápidos
        s_dur = blink ? FACE_BLINK_CLOSE_MS : (uint32_t)face_transition_ms(out.expr);
        s_blinking = blink;
    }

    // Cada ojo con su pose: mirada con muelle y retardo, perspectiva, respiración y gestos (enmienda 1)
    face_eye_pose_t pose[2];
    bool lively = s_target != FACE_DIZZY && s_target != FACE_SLEEPY;
    face_anim_step(&s_anim, now, out.gaze_x, out.gaze_y, out.quirk, out.quirk_ms, lively, s_target == FACE_SLEEPY,
                   pose);

    const face_geom_t *to = face_geom(s_target);
    float p = s_dur ? (float)(now - s_t0) / s_dur : 1;
    p = p > 1 ? 1 : p;
    face_geom_lerp(&s_from, to, s_blinking ? ease(p) : ease_back(p), &s_cur);
    if (s_cur.eye.spiral > 0) {
        s_spiral_angle = (s_spiral_angle + SPIRAL_DEG_S * 10 * FRAME_MS / 1000) % 3600;
    }

    for (int i = 0; i < 2; i++) {
        pose[i].dx += tox;
        pose[i].dy += toy;
    }
    if (visible()) {
        apply(&s_cur, pose, out.shift_x, out.shift_y);
    }

    if (s_bench && (int32_t)(now - s_bench_until) >= 0) {
        s_bench = false;
        face_brain_auto(&s_brain, now);
        uint32_t frames = g_render_count - s_bench_frames0;
        ESP_LOGI(TAG, "bench: %lu frames in %d ms = %lu fps", (unsigned long)frames, BENCH_MS,
                 (unsigned long)(frames * 1000 / BENCH_MS));
    } else if (s_bench) {
        // Animación continua: cambia de expresión y de mirada cada 300 ms
        static const face_expr_t seq[] = {FACE_SURPRISED, FACE_NEUTRAL, FACE_HAPPY, FACE_SAD};
        uint32_t k = (BENCH_MS - (s_bench_until - now)) / 300;
        face_brain_set(&s_brain, seq[k % 4], 0, now);
        s_brain.gaze_x = (k % 2) ? 1 : -1;
    }
}

// --- API ---

static void tap_cb(lv_event_t *e)
{
    face_brain_event(&s_brain, FACE_EV_TOUCH, lv_tick_get());  // REQ-CAR-10 (silencioso, decisión del usuario)
}

void ui_face_create(lv_obj_t *tile)
{
    s_tile = tile;
    s_spiral_buf[0] = make_spiral(1);
    s_spiral_buf[1] = make_spiral(-1);
    create_eye(&s_eyes[0], -1);
    create_eye(&s_eyes[1], 1);
    for (int i = 0; i < 2; i++) {
        if (s_spiral_buf[i]) {
            lv_image_set_src(s_eyes[i].spiral, s_spiral_buf[i]);
        }
    }
    // REQ-CAR-06: punto de no leídas, arriba
    s_dot = plain(tile, CCX_INFO);
    lv_obj_set_size(s_dot, 18, 18);
    lv_obj_set_style_radius(s_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(s_dot, LV_ALIGN_TOP_MID, 0, 48);
    lv_obj_add_flag(s_dot, LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_event_cb(tile, tap_cb, LV_EVENT_SHORT_CLICKED, NULL);

    uint32_t now = lv_tick_get();
    face_brain_init(&s_brain, now, (uint32_t)esp_random());
    face_anim_init(&s_anim, now, (uint32_t)esp_random());
    face_tilt_init(&s_tilt);
    s_cur = *face_geom(FACE_NEUTRAL);
    s_from = s_cur;
    face_eye_pose_t pose[2];
    face_anim_step(&s_anim, now, 0, 0, FACE_QUIRK_NONE, 0, true, false, pose);
    apply(&s_cur, pose, 0, 0);
    lv_timer_create(frame_cb, FRAME_MS, NULL);
}

void ui_face_notify_changed(void)
{
    int n = notify_unread();
    if (n == 0) {
        lv_obj_add_flag(s_dot, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_set_style_bg_color(s_dot, CCX_PRIO_COLOR(notify_max_unread_prio()), 0);
    lv_obj_remove_flag(s_dot, LV_OBJ_FLAG_HIDDEN);
}

void ui_face_alert(const notify_item_t *it)
{
    uint32_t now = lv_tick_get();
    // REQ-CAR-10: por prioridad; la batería baja del sistema tiene su propia reacción
    if (!strcmp(it->source, "system") && !strcmp(it->ext_id, "battery")) {
        face_brain_event(&s_brain, FACE_EV_BATTERY_LOW, now);
        return;
    }
    face_brain_event(&s_brain,
                     it->prio >= NOTIFY_PRIO_URGENT  ? FACE_EV_NOTIFY_URGENT
                     : it->prio == NOTIFY_PRIO_WARNING ? FACE_EV_NOTIFY_WARNING
                                                       : FACE_EV_NOTIFY_INFO,
                     now);
}

void ui_face_wake(void)
{
    // REQ-PRE-03: al encender, de sleepy a neutral pasando por surprised; el brillo lo pone la presencia
    face_brain_event(&s_brain, FACE_EV_INTERACTION, lv_tick_get());
    s_dim = false;
}

void ui_face_interaction(void)
{
    face_brain_event(&s_brain, FACE_EV_INTERACTION, lv_tick_get());
}

uint32_t ui_face_sleepy_ms(void)
{
    return s_brain.sleepy_after_ms;
}

void ui_face_set(int expr, uint32_t duration_ms)
{
    face_brain_set(&s_brain, (face_expr_t)expr, duration_ms, lv_tick_get());
}

void ui_face_focus(bool on)
{
    face_brain_focus(&s_brain, on, lv_tick_get());  // REQ-POM-11
}

void ui_face_auto(void)
{
    face_brain_auto(&s_brain, lv_tick_get());
}

void ui_face_idle_times(uint32_t bored_s, uint32_t sleepy_s)
{
    s_brain.bored_after_ms = bored_s * 1000;
    s_brain.sleepy_after_ms = sleepy_s * 1000;
    s_brain.last_activity = lv_tick_get();
}


void ui_face_quirk(int quirk)
{
    face_brain_quirk(&s_brain, (face_quirk_t)quirk, lv_tick_get());
}

void ui_face_look(float gx, float gy)
{
    s_brain.gaze_x = gx;
    s_brain.gaze_y = gy;
    s_brain.next_gaze = lv_tick_get() + 4000;  // la mantiene unos segundos
}

void ui_face_tilt_status(void)
{
    float acc[3] = {0};
    bool ok = motion_get_accel(acc);
    const face_tilt_t *t = &s_tilt;
    printf("tilt: %s, imu %s, map x=%c%d y=%c%d\n", s_tilt_on ? "on" : "off", ok ? "ok" : "missing",
           s_tilt_map.x_sign > 0 ? '+' : '-', s_tilt_map.x_axis, s_tilt_map.y_sign > 0 ? '+' : '-', s_tilt_map.y_axis);
    printf("accel: %.3f %.3f %.3f g | gravity %.3f %.3f %.3f | rest %.3f %.3f %.3f\n", (double)acc[0],
           (double)acc[1], (double)acc[2], (double)t->u[0], (double)t->u[1], (double)t->u[2], (double)t->b[0],
           (double)t->b[1], (double)t->b[2]);
    printf("angle: x %.1f deg y %.1f deg | eyes %.1f %.1f px | still %.1f s%s | gaze %.0f%%\n", (double)t->tx,
           (double)t->ty, (double)t->ox, (double)t->oy, (double)t->still_s, t->rebasing ? " (new rest)" : "",
           (double)(t->drift * 100));
}

void ui_face_tilt_enable(bool on)
{
    s_tilt_on = on;
}

void ui_face_tilt_map(int x_axis, int x_sign, int y_axis, int y_sign)
{
    if (x_axis < 0 || x_axis > 2 || y_axis < 0 || y_axis > 2 || x_axis == y_axis) {
        return;
    }
    s_tilt_map = (face_tilt_map_t){x_axis, y_axis, x_sign, y_sign};
}

void ui_face_bench(void)
{
    s_bench = true;
    s_bench_until = lv_tick_get() + BENCH_MS;
    s_bench_frames0 = g_render_count;
}
