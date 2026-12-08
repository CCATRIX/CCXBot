// CCXBot · detector de agitado (REQ-CAR-12) y de «movida» (REQ-PRE-06)
#include "shake.h"

#include <math.h>

void shake_init(shake_t *s)
{
    *s = (shake_t){0};
    s->move_g = MOVE_G_DEFAULT;
}

shake_event_t shake_step(shake_t *s, uint32_t now, float ax, float ay, float az)
{
    const float a[3] = {ax, ay, az};
    s->moved = false;
    s->dev = 0;
    if (s->warmup < SHAKE_WARMUP) {
        // Arranque: la gravedad estimada sigue directamente a la lectura; no se detecta nada
        for (int i = 0; i < 3; i++) s->lp[i] = a[i];
        s->warmup++;
        return SHAKE_NONE;
    }
    float dev2 = 0;
    for (int i = 0; i < 3; i++) {
        float d = a[i] - s->lp[i];
        dev2 += d * d;
        s->lp[i] += 0.05f * d;  // la gravedad cambia despacio
    }
    s->dev = sqrtf(dev2);
    if (s->dev > s->move_g && now - s->move_last >= MOVE_REFRACTORY_MS) {
        s->moved = true;
        s->move_last = now;
    }
    if (s->dev > SHAKE_DEV_G) {
        if (s->burst_count == 0 || now - s->burst_last > SHAKE_GAP_MS) {
            s->burst_start = now;
            s->burst_count = 0;
        }
        s->burst_count++;
        s->burst_last = now;
        if (!s->shaking && s->burst_count >= SHAKE_MIN_SAMPLES && now - s->burst_start >= SHAKE_MIN_MS) {
            s->shaking = true;
            return SHAKE_START;
        }
    } else if (s->shaking && now - s->burst_last > SHAKE_END_MS) {
        s->shaking = false;
        s->burst_count = 0;
        return SHAKE_END;
    }
    return SHAKE_NONE;
}
