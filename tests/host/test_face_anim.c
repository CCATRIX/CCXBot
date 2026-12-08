// REQ-CAR-08 (enmienda 1): cada ojo con su pose
#include <math.h>
#include "check.h"
#include "face_anim.h"
#include "face_brain.h"

static void run(face_anim_t *a, uint32_t *t, uint32_t ms, float gx, float gy, face_quirk_t q, uint32_t q0,
                bool lively, face_eye_pose_t p[2])
{
    for (uint32_t k = 0; k < ms; k += 25) {
        *t += 25;
        face_anim_step(a, *t, gx, gy, q, *t - q0, lively, false, p);
    }
}

// El ojo cabe en la pantalla redonda: extremos y esquinas del rectángulo redondeado
static bool inside(const face_drawn_eye_t *d)
{
    const float R = FACE_SIZE / 2.0f - 2, c = FACE_SIZE / 2.0f;
    float k = d->radius * (1 - 0.70710678f);
    float px[] = {d->cx - d->w / 2, d->cx + d->w / 2, d->cx, d->cx, d->cx - d->w / 2 + k, d->cx + d->w / 2 - k,
                  d->cx - d->w / 2 + k, d->cx + d->w / 2 - k};
    float py[] = {d->cy, d->cy, d->cy - d->h / 2, d->cy + d->h / 2, d->cy - d->h / 2 + k, d->cy - d->h / 2 + k,
                  d->cy + d->h / 2 - k, d->cy + d->h / 2 - k};
    for (int i = 0; i < 8; i++) {
        if (hypotf(px[i] - c, py[i] - c) > R) return false;
    }
    return true;
}

void test_face_anim(void)
{
    printf("face_anim\n");
    face_anim_t a;
    face_eye_pose_t p[2];
    uint32_t t = 1000;

    // Se asienta en la mirada, pasándose un poco por el camino (muelle con rebote)
    face_anim_init(&a, t, 1);
    float maxp = 0;
    for (int k = 0; k < 40; k++) {
        run(&a, &t, 25, 1, 0, FACE_QUIRK_NONE, 0, false, p);
        if (a.x[1].p > maxp) maxp = a.x[1].p;
    }
    CHECK(maxp > 1.05f && maxp < 1.3f);
    CHECK(fabsf(a.x[0].p - 1) < 0.02f && fabsf(a.x[1].p - 1) < 0.02f);
    // Perspectiva: mirando a la derecha, el ojo derecho es más grande que el izquierdo
    CHECK(p[1].sx > p[0].sx && p[1].sy > p[0].sy);
    CHECK(p[0].dx > 30 && p[1].dx > 30);  // se mueve el ojo entero, no solo el reflejo
    CHECK(p[1].glint_x > 20);

    // Retardo: al mirar a la izquierda va delante el ojo izquierdo
    run(&a, &t, 25, -1, 0, FACE_QUIRK_NONE, 0, false, p);
    run(&a, &t, 25, -1, 0, FACE_QUIRK_NONE, 0, false, p);
    CHECK(a.x[0].p < a.x[1].p);
    run(&a, &t, 1000, -1, 0, FACE_QUIRK_NONE, 0, false, p);
    CHECK(fabsf(a.x[0].p + 1) < 0.02f && fabsf(a.x[1].p + 1) < 0.02f);

    // Mirar abajo baja el párpado; mirar arriba, no
    run(&a, &t, 1000, 0, 1, FACE_QUIRK_NONE, 0, false, p);
    CHECK(p[0].lid > 0.15f && p[1].lid > 0.15f && p[0].dy > 15);
    run(&a, &t, 1000, 0, -1, FACE_QUIRK_NONE, 0, false, p);
    CHECK(p[0].lid < 0.01f && p[0].dy < -15);

    // Gestos
    face_eye_pose_t q[2];
    for (int s = 0; s < 2; s++) face_pose_eye(s ? 1 : -1, 0, 0, 0, 0, &q[s]);
    CHECK(q[0].sx == q[1].sx && q[0].sy == 1 && q[0].lid == 0);  // mirando al frente, iguales
    face_eye_pose_t w0 = q[0], w1 = q[1];
    face_quirk_apply(FACE_QUIRK_WINK_L, FACE_QUIRK_WINK_MS / 2, -1, &w0);
    face_quirk_apply(FACE_QUIRK_WINK_L, FACE_QUIRK_WINK_MS / 2, 1, &w1);
    CHECK(w0.sy < 0.2f && w1.sy > 1);
    face_eye_pose_t c0 = q[0], c1 = q[1];
    face_quirk_apply(FACE_QUIRK_CURIOUS_R, 900, -1, &c0);
    face_quirk_apply(FACE_QUIRK_CURIOUS_R, 900, 1, &c1);
    CHECK(c1.sy > c0.sy && c0.lid > 0.3f && c1.dy < c0.dy);
    face_eye_pose_t e0 = q[0];
    face_quirk_apply(FACE_QUIRK_CURIOUS_R, FACE_QUIRK_CURIOUS_MS, -1, &e0);
    CHECK(e0.lid == 0 && e0.sy == 1);  // al terminar, nada
    float min_dy = 0;
    for (uint32_t k = 0; k < FACE_QUIRK_HOP_MS; k += 10) {
        face_eye_pose_t h = q[0];
        face_quirk_apply(FACE_QUIRK_HOP, k, -1, &h);
        if (h.dy < min_dy) min_dy = h.dy;
    }
    CHECK(min_dy < -15);

    // Ningún ojo se sale de la pantalla redonda: todas las expresiones, miradas extremas con rebote,
    // gestos y desplazamiento AMOLED de ±12 px
    static const float G[][2] = {{1, 0.7f}, {-1, 0.7f}, {1, -0.7f}, {-1, -0.7f}, {0, 0}, {1, 0}, {-1, 0}};
    int out_of_screen = 0, nans = 0;
    for (int e = 0; e < FACE_COUNT; e++) {
        const face_geom_t *g = face_geom((face_expr_t)e);
        face_eye_t right;
        face_eye_mirror(&g->eye, &right);
        for (int qk = 0; qk < FACE_QUIRK_COUNT; qk++) {
            face_anim_init(&a, t, 3 + e);
            uint32_t q0 = t;
            for (int gi = 0; gi < 7; gi++) {
                for (int k = 0; k < 30; k++) {
                    run(&a, &t, 25, G[gi][0], G[gi][1], (face_quirk_t)qk, q0 + gi * 200, true, p);
                    for (int sx = -12; sx <= 12; sx += 24) {
                        for (int sy = -12; sy <= 12; sy += 24) {
                            face_drawn_eye_t d;
                            face_eye_compose(g, -1, &g->eye, &p[0], sx, sy, &d);
                            out_of_screen += !inside(&d);
                            nans += isnan(d.cx) || isnan(d.w);
                            face_eye_compose(g, 1, &right, &p[1], sx, sy, &d);
                            out_of_screen += !inside(&d);
                        }
                    }
                }
            }
        }
    }
    CHECK(out_of_screen == 0);
    CHECK(nans == 0);

    // El comportamiento lanza gestos en reposo y el toque hace el saltito
    face_brain_t b;
    face_out_t o;
    face_brain_init(&b, 0, 99);
    int quirks = 0;
    face_quirk_t last = FACE_QUIRK_NONE;
    for (uint32_t now = 0; now < 4 * 60 * 1000; now += 25) {
        face_brain_tick(&b, now, false, &o);
        if (o.quirk != FACE_QUIRK_NONE && o.quirk != last) quirks++;
        last = o.quirk;
        b.last_activity = now;  // que no se aburra
    }
    CHECK(quirks >= 4);
    face_brain_event(&b, FACE_EV_TOUCH, 300000);
    face_brain_tick(&b, 300010, false, &o);
    CHECK(o.expr == FACE_HAPPY && o.quirk == FACE_QUIRK_HOP);
}
