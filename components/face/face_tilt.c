// CCXBot · los ojos se deslizan al inclinar la placa (SPEC-004, enmienda 3: REQ-CAR-20..22)
// Idea tomada de deskbot (github.com/summer-exe/deskbot, Apache-2.0): deslizar los ojos hacia el lado que baja con
// un muelle y tomar una nueva posición de reposo cuando se queda quieta. Implementación propia, más simple: solo
// acelerómetro (sin giroscopio) y sin giro de la cara.
#include "face_tilt.h"

#include <math.h>
#include <string.h>

#define RAD2DEG 57.29578f

static float clampf(float v, float a, float b)
{
    return v < a ? a : v > b ? b : v;
}

static float dist3(const float a[3], const float b[3])
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

void face_tilt_init(face_tilt_t *t)
{
    memset(t, 0, sizeof(*t));
    t->drift = 1;
}

void face_tilt_step(face_tilt_t *t, float dt, const float acc[3], const face_tilt_map_t *m, bool enabled, float *ox,
                    float *oy)
{
    dt = clampf(dt, 0.001f, 0.1f);
    float n = sqrtf(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
    if (n > 0.3f && n < 3.0f) {  // lectura válida: se actualiza la gravedad
        float a[3] = {acc[0] / n, acc[1] / n, acc[2] / n};
        if (!t->init) {
            memcpy(t->u, a, sizeof(a));
            memcpy(t->b, a, sizeof(a));
            memcpy(t->anchor, a, sizeof(a));
            t->init = true;
        }
        float k = 1 - expf(-dt / FACE_TILT_LP_TAU);
        for (int i = 0; i < 3; i++) t->u[i] += k * (a[i] - t->u[i]);
    }
    if (!t->init) {
        *ox = *oy = 0;
        return;
    }

    // ¿Quieta? Si la gravedad no se aparta del ancla más de STILL_DEG durante STILL_S, esa es la nueva posición de
    // reposo y los ojos vuelven al centro con suavidad (REQ-CAR-20).
    if (dist3(t->u, t->anchor) * RAD2DEG > FACE_TILT_STILL_DEG) {
        memcpy(t->anchor, t->u, sizeof(t->u));
        t->still_s = 0;
        t->rebasing = false;
    } else {
        t->still_s += dt;
        if (t->still_s >= FACE_TILT_STILL_S) t->rebasing = true;
    }
    if (t->rebasing) {
        float k = 1 - expf(-dt / FACE_TILT_REBASE_TAU);
        for (int i = 0; i < 3; i++) t->b[i] += k * (t->u[i] - t->b[i]);
    }

    // Inclinación en los ejes de la pantalla: cambio de la componente de la gravedad en cada eje
    float du_x = m->x_sign * (t->u[m->x_axis] - t->b[m->x_axis]);
    float du_y = m->y_sign * (t->u[m->y_axis] - t->b[m->y_axis]);
    t->tx = asinf(clampf(du_x, -1, 1)) * RAD2DEG;
    t->ty = asinf(clampf(du_y, -1, 1)) * RAD2DEG;

    // Objetivo: proporcional fuera de la zona muerta y acotado al máximo; los ojos van hacia donde apunta la gravedad
    float tox = 0, toy = 0;
    float mag = sqrtf(t->tx * t->tx + t->ty * t->ty);
    if (enabled && mag > FACE_TILT_DEADZONE_DEG) {
        float keep = (mag - FACE_TILT_DEADZONE_DEG) / mag;
        tox = t->tx * keep * FACE_TILT_GAIN_PX;
        toy = t->ty * keep * FACE_TILT_GAIN_PX;
        float om = sqrtf(tox * tox + toy * toy);
        if (om > FACE_TILT_MAX_PX) {
            tox *= FACE_TILT_MAX_PX / om;
            toy *= FACE_TILT_MAX_PX / om;
        }
    }

    // Muelle amortiguado (Euler semi-implícito en pasos de 4 ms)
    const float K = FACE_TILT_K, D = 2 * FACE_TILT_ZETA * sqrtf(FACE_TILT_K);
    int steps = (int)ceilf(dt / 0.004f);
    float h = dt / steps;
    for (int s = 0; s < steps; s++) {
        t->vx += (K * (tox - t->ox) - D * t->vx) * h;
        t->ox += t->vx * h;
        t->vy += (K * (toy - t->oy) - D * t->vy) * h;
        t->oy += t->vy * h;
    }

    // Mirada aleatoria atenuada mientras los ojos están desplazados (REQ-CAR-20)
    float off = sqrtf(t->ox * t->ox + t->oy * t->oy);
    float want = off > 3 ? 0 : 1;
    t->drift += (want - t->drift) * (1 - expf(-dt / (want > t->drift ? 0.4f : 0.1f)));
    *ox = t->ox;
    *oy = t->oy;
}
