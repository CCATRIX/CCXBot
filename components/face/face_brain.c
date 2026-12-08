// CCXBot · comportamiento de la cara (REQ-CAR-07..11, REQ-CAR-15, REQ-CAR-16)
#include "face_brain.h"

#define TOUCH_HAPPY_MS     2000
#define SURPRISE_MS        2000
#define DIZZY_TAIL_MS      3000
#define BATTERY_SAD_MS     5000
#define GLANCE_MS          1200
#define SHIFT_MAX_PX       12
#define GAZE_MIN_MS        1500   // la mirada cambia cada 1,5–5 s (enmienda 1: más viva)
#define GAZE_MAX_MS        5000
#define QUIRK_MIN_MS       12000  // un gesto cada 12–40 s
#define QUIRK_MAX_MS       40000

// Tiempos con desbordamiento de uint32 (ms desde el arranque): comparar diferencias con signo.
static bool reached(uint32_t now, uint32_t t)
{
    return (int32_t)(now - t) >= 0;
}

static uint32_t rnd(face_brain_t *b)
{
    b->rng = b->rng * 1664525u + 1013904223u;  // LCG: suficiente para variar parpadeos y miradas
    return b->rng >> 8;
}

static uint32_t rnd_range(face_brain_t *b, uint32_t lo, uint32_t hi)
{
    return lo + rnd(b) % (hi - lo + 1);
}

static float rnd_unit(face_brain_t *b)
{
    return (float)(rnd(b) % 2001) / 1000.0f - 1.0f;  // -1..1
}

void face_brain_init(face_brain_t *b, uint32_t now, uint32_t seed)
{
    *b = (face_brain_t){0};
    b->bored_after_ms = 5 * 60 * 1000;
    b->sleepy_after_ms = 15 * 60 * 1000;
    b->shift_every_ms = 2 * 60 * 1000;
    b->rng = seed ? seed : 1;
    b->last_activity = now;
    b->temp_expr = FACE_COUNT;
    b->after_temp = FACE_COUNT;
    b->next_blink = now + rnd_range(b, 2000, 6000);
    b->next_gaze = now + rnd_range(b, GAZE_MIN_MS, GAZE_MAX_MS);
    b->next_quirk = now + rnd_range(b, QUIRK_MIN_MS, QUIRK_MAX_MS);
    b->next_shift = now + b->shift_every_ms;
}

static void temp(face_brain_t *b, face_expr_t e, uint32_t ms, uint32_t now, face_expr_t after)
{
    b->temp_expr = e;
    b->temp_until = now + ms;
    b->after_temp = after;
}

static face_expr_t base_expr(const face_brain_t *b, uint32_t now)
{
    if (b->focus) {
        return FACE_FOCUSED;  // REQ-POM-11
    }
    uint32_t idle = now - b->last_activity;
    if (idle >= b->sleepy_after_ms) {
        return FACE_SLEEPY;
    }
    if (idle >= b->bored_after_ms) {
        return FACE_BORED;
    }
    return FACE_NEUTRAL;
}

static void wake(face_brain_t *b, uint32_t now)
{
    // REQ-CAR-09: desde dormido se despierta pasando por sorprendido.
    bool sleeping = base_expr(b, now) == FACE_SLEEPY;
    b->last_activity = now;
    if (sleeping) {
        temp(b, FACE_SURPRISED, 600, now, FACE_COUNT);
    }
}

void face_brain_event(face_brain_t *b, face_event_t ev, uint32_t now)
{
    switch (ev) {
    case FACE_EV_TOUCH:
        if (base_expr(b, now) == FACE_SLEEPY) {
            wake(b, now);
        } else {
            b->last_activity = now;
            temp(b, FACE_HAPPY, TOUCH_HAPPY_MS, now, FACE_COUNT);
            face_brain_quirk(b, FACE_QUIRK_HOP, now);  // saltito de alegría
        }
        b->urgent_sad = false;  // tocarla es atenderla
        break;
    case FACE_EV_INTERACTION:
        wake(b, now);
        break;
    case FACE_EV_SHAKE_START:
        b->last_activity = now;
        b->shaking = true;
        break;
    case FACE_EV_SHAKE_END:
        if (b->shaking) {
            b->shaking = false;
            b->dizzy_until = now + DIZZY_TAIL_MS;
        }
        break;
    case FACE_EV_NOTIFY_INFO:
        // Un parpadeo y una mirada hacia arriba
        b->blink_start = now;
        b->blink_twice = false;
        b->gaze_x = 0;
        b->gaze_y = -1;
        b->next_gaze = now + GLANCE_MS;
        break;
    case FACE_EV_NOTIFY_WARNING:
        wake(b, now);
        temp(b, FACE_SURPRISED, SURPRISE_MS, now, FACE_COUNT);
        break;
    case FACE_EV_NOTIFY_URGENT:
        wake(b, now);
        temp(b, FACE_SURPRISED, SURPRISE_MS, now, FACE_COUNT);
        b->urgent_sad = true;
        break;
    case FACE_EV_BATTERY_LOW:
        temp(b, FACE_SAD, BATTERY_SAD_MS, now, FACE_COUNT);
        break;
    }
}

void face_brain_set(face_brain_t *b, face_expr_t e, uint32_t duration_ms, uint32_t now)
{
    if ((unsigned)e >= FACE_COUNT) {
        return;
    }
    b->last_activity = now;
    b->forced = duration_ms == 0;
    temp(b, e, duration_ms, now, FACE_COUNT);
}

static uint32_t quirk_len(face_quirk_t q)
{
    switch (q) {
    case FACE_QUIRK_WINK_L:
    case FACE_QUIRK_WINK_R: return FACE_QUIRK_WINK_MS;
    case FACE_QUIRK_CURIOUS_L:
    case FACE_QUIRK_CURIOUS_R: return FACE_QUIRK_CURIOUS_MS;
    case FACE_QUIRK_HOP: return FACE_QUIRK_HOP_MS + 40;
    case FACE_QUIRK_SCAN: return FACE_QUIRK_SCAN_MS;
    default: return 0;
    }
}

void face_brain_quirk(face_brain_t *b, face_quirk_t q, uint32_t now)
{
    if ((unsigned)q >= FACE_QUIRK_COUNT) {
        return;
    }
    b->quirk = q;
    b->quirk_start = now;
}

void face_brain_focus(face_brain_t *b, bool on, uint32_t now)
{
    if (b->focus && !on) {
        b->last_activity = now;  // al acabar el trabajo no pasa de golpe a aburrida
    }
    b->focus = on;
}

void face_brain_auto(face_brain_t *b, uint32_t now)
{
    b->forced = false;
    b->temp_expr = FACE_COUNT;
    b->last_activity = now;
}

static bool can_blink(face_expr_t e)
{
    return e == FACE_NEUTRAL || e == FACE_BORED || e == FACE_SAD || e == FACE_SURPRISED || e == FACE_FOCUSED;
}

static bool can_look(face_expr_t e)
{
    return e != FACE_DIZZY && e != FACE_SLEEPY && e != FACE_BLINK;
}

void face_brain_tick(face_brain_t *b, uint32_t now, bool urgent_unread, face_out_t *out)
{
    if (!urgent_unread) {
        b->urgent_sad = false;  // se leyó o se borró
    }
    // Reacción temporal vencida
    if (b->temp_expr != FACE_COUNT && !b->forced && reached(now, b->temp_until)) {
        face_expr_t next = b->after_temp;
        b->temp_expr = FACE_COUNT;
        b->after_temp = FACE_COUNT;
        if (next != FACE_COUNT) {
            temp(b, next, SURPRISE_MS, now, FACE_COUNT);
        }
    }

    // Prioridad: mareado > fijada o reacción > triste por urgente > reposo
    face_expr_t e;
    if (b->shaking || (b->dizzy_until && !reached(now, b->dizzy_until))) {
        e = FACE_DIZZY;
    } else if (b->temp_expr != FACE_COUNT) {
        e = b->temp_expr;
    } else if (b->urgent_sad) {
        e = FACE_SAD;
    } else {
        e = base_expr(b, now);
    }

    // Parpadeo (REQ-CAR-08): solo en expresiones con ojos abiertos
    if (!b->blink_start && reached(now, b->next_blink)) {
        b->blink_start = now;
        b->blink_twice = rnd(b) % 5 == 0;
        b->next_blink = now + rnd_range(b, 2000, 6000);
    }
    if (b->blink_start) {
        uint32_t t = now - b->blink_start;
        uint32_t len = b->blink_twice ? 2 * FACE_BLINK_MS + 80 : FACE_BLINK_MS;
        if (t >= len) {
            b->blink_start = 0;
        } else if (can_blink(e)) {
            uint32_t k = t % (FACE_BLINK_MS + 80);
            if (k < FACE_BLINK_CLOSE_MS) {
                e = FACE_BLINK;
            }
        }
    }

    // Gestos (enmienda 1): de vez en cuando, solo en reposo despierto
    if (b->quirk != FACE_QUIRK_NONE && now - b->quirk_start >= quirk_len(b->quirk)) {
        b->quirk = FACE_QUIRK_NONE;
    }
    if (reached(now, b->next_quirk)) {
        b->next_quirk = now + rnd_range(b, QUIRK_MIN_MS, QUIRK_MAX_MS);
        if (b->quirk == FACE_QUIRK_NONE && (e == FACE_NEUTRAL || e == FACE_BORED)) {
            // Reparto: mirar alrededor 35 %, curioso 30 %, guiño 20 %, saltito 15 %
            uint32_t r = rnd(b) % 100;
            bool left = rnd(b) % 2;
            face_quirk_t q = r < 35 ? FACE_QUIRK_SCAN
                             : r < 65 ? (left ? FACE_QUIRK_CURIOUS_L : FACE_QUIRK_CURIOUS_R)
                             : r < 85 ? (left ? FACE_QUIRK_WINK_L : FACE_QUIRK_WINK_R)
                                      : FACE_QUIRK_HOP;
            face_brain_quirk(b, q, now);
        }
    }

    // Mirada (REQ-CAR-08)
    if (reached(now, b->next_gaze)) {
        b->next_gaze = now + rnd_range(b, GAZE_MIN_MS, GAZE_MAX_MS);
        bool center = rnd(b) % 3 == 0;
        b->gaze_x = center ? 0 : rnd_unit(b);
        b->gaze_y = center ? 0 : rnd_unit(b) * 0.7f;
    }
    float gx = b->gaze_x, gy = b->gaze_y;
    if (b->quirk == FACE_QUIRK_SCAN) {
        // Mira a un lado, al otro y vuelve al centro
        uint32_t t = now - b->quirk_start;
        gx = t < 450 ? -1 : t < 950 ? 1 : 0;
        gy = 0;
        b->next_gaze = now + GAZE_MIN_MS;
    }

    // Desplazamiento de toda la cara (REQ-CAR-15)
    if (reached(now, b->next_shift)) {
        b->next_shift = now + b->shift_every_ms;
        b->shift_x = (int8_t)((int)rnd_range(b, 0, 2 * SHIFT_MAX_PX) - SHIFT_MAX_PX);
        b->shift_y = (int8_t)((int)rnd_range(b, 0, 2 * SHIFT_MAX_PX) - SHIFT_MAX_PX);
    }

    out->expr = e;
    float look = e == FACE_FOCUSED ? 0.25f : 1.0f;  // REQ-POM-11: mirada al frente, pocos movimientos
    out->gaze_x = can_look(e) ? gx * look : 0;
    out->gaze_y = can_look(e) ? gy * look : 0;
    out->quirk = can_look(e) ? b->quirk : FACE_QUIRK_NONE;
    out->quirk_ms = now - b->quirk_start;
    out->shift_x = b->shift_x;
    out->shift_y = b->shift_y;
    out->dim = e == FACE_SLEEPY;  // REQ-CAR-16
}
