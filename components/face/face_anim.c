// CCXBot · vida de los ojos (REQ-CAR-08, enmienda 1 de la SPEC-004)
#include "face_anim.h"

#include <math.h>

#define PI_F          3.14159265f
#define SPRING_W      26.0f   // rad/s (~4 Hz): llega en ~150 ms…
#define SPRING_ZETA   0.5f    // …y se pasa ~15 % antes de asentarse: más vivo y más «dibujo animado»
#define SUBSTEP_MS    4
#define PERSPECTIVE   0.07f   // el ojo del lado hacia el que mira crece un 7 % y el otro encoge
#define LOOK_DOWN_LID 0.22f   // al mirar abajo, el párpado acompaña
#define STRETCH_MAX   0.12f
#define BREATH_MS     4200
#define BREATH_SLEEPY_MS 6500

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static uint32_t rnd(face_anim_t *a)
{
    a->rng = a->rng * 1664525u + 1013904223u;
    return a->rng >> 8;
}

void face_anim_init(face_anim_t *a, uint32_t now, uint32_t seed)
{
    *a = (face_anim_t){0};
    a->rng = seed ? seed : 7;
    a->pend_eye = -1;
    a->last_now = now;
    a->next_micro = now + 800;
    a->init = true;
}

static void spring_step(face_spring_t *s, float target, float dt)
{
    float acc = SPRING_W * SPRING_W * (target - s->p) - 2 * SPRING_ZETA * SPRING_W * s->v;
    s->v += acc * dt;
    s->p += s->v * dt;
}

void face_pose_eye(int side, float gx, float gy, float vx, float vy, face_eye_pose_t *p)
{
    float near = side * gx;  // > 0: este ojo está del lado hacia el que mira
    p->dx = gx * FACE_GAZE_EYE_X;
    p->dy = gy * FACE_GAZE_EYE_Y;
    p->sx = 1 + PERSPECTIVE * near - 0.04f * fabsf(gx);  // girar la «cabeza» estrecha un poco los dos
    p->sy = 1 + PERSPECTIVE * 0.8f * near;
    p->lid = 0;
    if (gy < 0) {
        p->sy *= 1 + 0.05f * -gy;  // mirar arriba abre los ojos
    } else {
        p->lid = LOOK_DOWN_LID * gy;
        p->sy *= 1 - 0.04f * gy;
    }
    // Estirado con la velocidad (squash & stretch)
    float sh = clampf(fabsf(vx) * 0.018f, 0, STRETCH_MAX);
    float sv = clampf(fabsf(vy) * 0.018f, 0, STRETCH_MAX);
    p->sx *= (1 + sh) * (1 - 0.6f * sv);
    p->sy *= (1 + sv) * (1 - 0.6f * sh);
    p->glint_x = gx * FACE_GAZE_GLINT_X;
    p->glint_y = gy * FACE_GAZE_GLINT_Y;
}

static float bump(float u)  // 0 → 1 → 0
{
    return u <= 0 || u >= 1 ? 0 : sinf(PI_F * u);
}

static float envelope(uint32_t t, uint32_t len, uint32_t in, uint32_t out)  // sube, se mantiene y baja
{
    if (t >= len) return 0;
    if (t < in) return sinf(PI_F / 2 * t / in);
    if (t > len - out) return sinf(PI_F / 2 * (len - t) / out);
    return 1;
}

void face_quirk_apply(face_quirk_t q, uint32_t t, int side, face_eye_pose_t *p)
{
    bool left = side < 0;
    switch (q) {
    case FACE_QUIRK_WINK_L:
    case FACE_QUIRK_WINK_R: {
        float b = bump((float)t / FACE_QUIRK_WINK_MS);
        bool mine = left == (q == FACE_QUIRK_WINK_L);
        if (mine) {
            p->sy *= 1 - 0.9f * b;  // se cierra hacia el centro, como el parpadeo
            p->sx *= 1 + 0.08f * b;
        } else {
            p->sy *= 1 + 0.06f * b;  // el otro se abre un poco: complicidad
            p->dy -= 4 * b;
        }
        break;
    }
    case FACE_QUIRK_CURIOUS_L:
    case FACE_QUIRK_CURIOUS_R: {
        float a = envelope(t, FACE_QUIRK_CURIOUS_MS, 180, 260);
        bool big = left == (q == FACE_QUIRK_CURIOUS_L);
        if (big) {
            p->sy *= 1 + 0.14f * a;
            p->sx *= 1 + 0.06f * a;
            p->dy -= 8 * a;
        } else {
            p->lid += 0.38f * a;
            p->sy *= 1 - 0.10f * a;
            p->dy += 4 * a;
        }
        break;
    }
    case FACE_QUIRK_HOP: {
        // Dos botes que se apagan; el ojo derecho va 40 ms detrás. Al caer se aplasta un poco.
        int32_t tt = (int32_t)t - (left ? 0 : 40);
        if (tt <= 0 || tt >= FACE_QUIRK_HOP_MS) break;
        float u = (float)tt / FACE_QUIRK_HOP_MS;
        float s = sinf(2 * PI_F * u);
        p->dy -= 26 * fabsf(s) * (1 - u);
        float squash = (1 - fabsf(s)) * (1 - u) * 0.10f;  // en el suelo
        p->sy *= 1 - squash + 0.06f * fabsf(s) * (1 - u);
        p->sx *= 1 + squash;
        break;
    }
    default:
        break;
    }
}

void face_anim_step(face_anim_t *a, uint32_t now, float gx, float gy, face_quirk_t quirk, uint32_t quirk_ms,
                    bool lively, bool sleepy, face_eye_pose_t pose[2])
{
    uint32_t elapsed = now - a->last_now;
    if (elapsed > 200) elapsed = 200;  // tras una pausa larga, no se recupera de golpe
    a->last_now = now;
    a->breath_ms += elapsed;

    // Micromovimientos: los ojos nunca están del todo quietos
    if (lively && (int32_t)(now - a->next_micro) >= 0) {
        a->next_micro = now + 600 + rnd(a) % 1400;
        a->micro_x = ((float)(rnd(a) % 201) / 100 - 1) * 0.07f;
        a->micro_y = ((float)(rnd(a) % 201) / 100 - 1) * 0.05f;
    } else if (!lively) {
        a->micro_x = a->micro_y = 0;
    }
    gx = clampf(gx + a->micro_x, -1, 1);
    gy = clampf(gy + a->micro_y, -1, 1);

    // Nueva mirada: va delante el ojo del lado hacia el que se mueve; el otro la recibe FACE_LAG_MS después
    if (gx != a->last_gx || gy != a->last_gy) {
        int lead = gx >= a->last_gx ? 1 : 0;
        a->tx[lead] = gx;  // si el que va delante tenía algo pendiente, queda sustituido por esto
        a->ty[lead] = gy;
        a->pend_eye = 1 - lead;
        a->pend_x = gx;
        a->pend_y = gy;
        a->pend_at = now + FACE_LAG_MS;
        a->last_gx = gx;
        a->last_gy = gy;
    }
    if (a->pend_eye >= 0 && (int32_t)(now - a->pend_at) >= 0) {
        a->tx[a->pend_eye] = a->pend_x;
        a->ty[a->pend_eye] = a->pend_y;
        a->pend_eye = -1;
    }

    for (uint32_t done = 0; done < elapsed; done += SUBSTEP_MS) {
        float dt = (float)(elapsed - done < SUBSTEP_MS ? elapsed - done : SUBSTEP_MS) / 1000.0f;
        for (int i = 0; i < 2; i++) {
            spring_step(&a->x[i], a->tx[i], dt);
            spring_step(&a->y[i], a->ty[i], dt);
        }
    }

    // Respiración: sube y baja un poco, más lenta y profunda dormida
    uint32_t period = sleepy ? BREATH_SLEEPY_MS : BREATH_MS;
    float br = sinf(2 * PI_F * (float)(a->breath_ms % period) / period);
    float br_amp = sleepy ? 3.5f : 2.0f;

    for (int i = 0; i < 2; i++) {
        int side = i ? 1 : -1;
        face_pose_eye(side, a->x[i].p, a->y[i].p, a->x[i].v, a->y[i].v, &pose[i]);
        pose[i].dy += br_amp * br;
        pose[i].sy *= 1 + 0.012f * br;
        if (lively && quirk != FACE_QUIRK_NONE) {
            face_quirk_apply(quirk, quirk_ms, side, &pose[i]);
        }
        pose[i].lid = clampf(pose[i].lid, 0, 0.9f);
    }
}

void face_eye_compose(const face_geom_t *g, int side, const face_eye_t *e, const face_eye_pose_t *p, int shift_x,
                      int shift_y, face_drawn_eye_t *o)
{
    // Las transiciones con rebote (ui_face.c) pueden pasarse de los valores de la tabla: aquí se acotan.
    float smin = p->sx < p->sy ? p->sx : p->sy;
    o->cx = FACE_SIZE / 2.0f + side * g->sep / 2 + e->dx + g->look_x + p->dx + shift_x;
    o->cy = g->cy + e->dy + g->look_y + p->dy + shift_y;
    o->w = clampf(e->w * p->sx, 4, 200);
    o->h = clampf(e->h * p->sy, 4, 200);
    o->radius = clampf(e->radius * smin, 0, (o->w < o->h ? o->w : o->h) / 2);
    float lid = clampf(e->lid, 0, 1);
    o->lid = clampf(lid + p->lid * (1 - lid), 0, 0.95f);
    o->lid_angle = e->lid_angle;
    o->cut = clampf(e->cut, 0, 1);
    o->glint = p->sy < 0.45f ? 0 : clampf(e->glint * smin, 0, 60);  // ojo casi cerrado (guiño): sin reflejo
    o->glint_dx = (e->glint_dx + g->glint_x) * p->sx + p->glint_x;
    o->glint_dy = (e->glint_dy + g->glint_y) * p->sy + p->glint_y;
    o->spiral = clampf(e->spiral, 0, 1);

    // Si el ojo (con rebote, estirado y perspectiva) fuera a salirse de la pantalla redonda, se acerca al centro lo
    // justo. Solo pasa con los ojos grandes (sorprendido, mareado) mirando del todo hacia un lado.
    const float c = FACE_SIZE / 2.0f, lim = c - FACE_EDGE_MARGIN;
    for (int i = 0; i < 24 && face_eye_overflow(o, lim) > 0; i++) {
        o->cx = c + (o->cx - c) * 0.97f;
        o->cy = c + (o->cy - c) * 0.97f;
    }
}

float face_eye_overflow(const face_drawn_eye_t *d, float limit)
{
    // Distancia al centro de la pantalla de los 4 extremos y las 4 esquinas redondeadas, menos el límite
    const float c = FACE_SIZE / 2.0f;
    float k = d->radius * (1 - 0.70710678f), hw = d->w / 2, hh = d->h / 2;
    const float px[8] = {-hw, hw, 0, 0, -hw + k, hw - k, -hw + k, hw - k};
    const float py[8] = {0, 0, -hh, hh, -hh + k, -hh + k, hh - k, hh - k};
    float worst = -1e9f;
    for (int i = 0; i < 8; i++) {
        float dist = hypotf(d->cx + px[i] - c, d->cy + py[i] - c) - limit;
        if (dist > worst) worst = dist;
    }
    return worst;
}

const char *face_quirk_name(face_quirk_t q)
{
    static const char *const N[FACE_QUIRK_COUNT] = {"none", "wink-left", "wink-right", "curious-left",
                                                    "curious-right", "hop", "scan"};
    return (unsigned)q < FACE_QUIRK_COUNT ? N[q] : "?";
}
