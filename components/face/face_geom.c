// CCXBot · geometría de las expresiones (REQ-CAR-02, REQ-CAR-03). Diseño propio a partir de la idea del firmware
// original (ojos naranjas sobre negro); no reproduce sus imágenes.
#include "face_geom.h"
#include "face_anim.h"

#include <string.h>

#define EYE_W   104.0f   // enmienda 1 (2026-12-07): ojos más grandes, de 88×128 a 104×148 (proporción 1,42)
#define EYE_H   148.0f
#define SEP     186.0f
#define CY      233.0f

//                                    dx   dy    w      h      radius  lid   ang   cut   glint gx     gy     spiral
static const face_geom_t GEOM[FACE_COUNT] = {
    [FACE_NEUTRAL]   = {{0, 0, EYE_W, EYE_H, 52, 0, 0, 0, 26, -10, -40, 0}, SEP, CY},
    [FACE_BLINK]     = {{0, 0, EYE_W + 12, 14, 7, 0, 0, 0, 0, -18, 0, 0}, SEP, CY},
    [FACE_SLEEPY]    = {{0, 22, EYE_W + 8, 12, 6, 0, 0, 0, 0, -18, 0, 0}, SEP, CY},
    [FACE_BORED]     = {{0, 12, EYE_W + 4, EYE_H - 24, 52, 0.52f, -4, 0, 0, -18, -12, 0}, SEP, CY},
    [FACE_SURPRISED] = {{0, -10, 146, 146, 73, 0, 0, 0, 34, -14, -32, 0}, SEP + 14, CY},
    [FACE_SAD]       = {{0, 18, EYE_W, EYE_H - 18, 52, 0.34f, 20, 0, 16, -16, -6, 0}, SEP - 10, CY},
    [FACE_HAPPY]     = {{0, -4, 124, 124, 62, 0, 0, 0.40f, 0, -20, -34, 0}, SEP, CY},
    [FACE_DIZZY]     = {{0, 0, 132, 132, 66, 0, 0, 0, 0, 0, 0, 1}, SEP + 10, CY},
    // REQ-POM-11: algo entornados, párpado plano y bajo, un poco más bajo por dentro (decidido, no enfadado)
    [FACE_FOCUSED]   = {{0, 2, EYE_W, EYE_H - 8, 52, 0.26f, -12, 0, 22, -14, -14, 0}, SEP - 6, CY},
};

static const char *const NAMES[FACE_COUNT] = {
    "neutral", "blink", "sleepy", "bored", "surprised", "sad", "happy", "dizzy", "focused",
};

static const short TRANSITION_MS[FACE_COUNT] = {
    [FACE_NEUTRAL] = 220, [FACE_BLINK] = 75, [FACE_SLEEPY] = 300, [FACE_BORED] = 300,
    [FACE_SURPRISED] = 150, [FACE_SAD] = 300, [FACE_HAPPY] = 200, [FACE_DIZZY] = 250, [FACE_FOCUSED] = 300,
};

const face_geom_t *face_geom(face_expr_t e)
{
    return &GEOM[(unsigned)e < FACE_COUNT ? e : FACE_NEUTRAL];
}

const char *face_expr_name(face_expr_t e)
{
    return (unsigned)e < FACE_COUNT ? NAMES[e] : "?";
}

int face_expr_from_name(const char *name)
{
    for (int i = 0; i < FACE_COUNT; i++) {
        if (name && strcmp(name, NAMES[i]) == 0) {
            return i;
        }
    }
    return -1;
}

int face_transition_ms(face_expr_t to)
{
    return (unsigned)to < FACE_COUNT ? TRANSITION_MS[to] : 200;
}

static float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

void face_geom_lerp(const face_geom_t *a, const face_geom_t *b, float t, face_geom_t *out)
{
    if (t <= 0) {
        *out = *a;
        return;
    }
    if (t >= 1) {
        *out = *b;
        return;
    }
    // Todos los campos son float: se interpolan uno a uno (la espiral también, como opacidad: es su fundido).
    const float *pa = (const float *)a, *pb = (const float *)b;
    float *po = (float *)out;
    for (size_t i = 0; i < sizeof(face_geom_t) / sizeof(float); i++) {
        po[i] = lerp(pa[i], pb[i], t);
    }
}

void face_apply_gaze(face_geom_t *g, float gx, float gy)
{
    // Mirada común y rígida de los dos ojos. El firmware usa face_anim (cada ojo con su pose); esto queda para
    // comparar y para los tests.
    gx = gx < -1 ? -1 : gx > 1 ? 1 : gx;
    gy = gy < -1 ? -1 : gy > 1 ? 1 : gy;
    g->look_x = gx * FACE_GAZE_EYE_X;
    g->look_y = gy * FACE_GAZE_EYE_Y;
    g->glint_x = gx * FACE_GAZE_GLINT_X;
    g->glint_y = gy * FACE_GAZE_GLINT_Y;
}

void face_eye_mirror(const face_eye_t *l, face_eye_t *r)
{
    *r = *l;
    r->dx = -l->dx;
    r->lid_angle = -l->lid_angle;
    r->glint_dx = l->glint_dx;  // el reflejo queda arriba a la izquierda en los dos ojos: misma fuente de luz
}
