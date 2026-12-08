// REQ-CAR-12 (AC-CAR-09): agitado sí, golpe no
#include <math.h>
#include "check.h"
#include "shake.h"

void test_shake(void)
{
    printf("shake\n");
    shake_t s;
    uint32_t t = 0;
    int starts = 0, ends = 0;

    // Arranque con lecturas basura (0 g y luego picos): nada durante el calentamiento
    shake_init(&s);
    for (int i = 0; i < SHAKE_WARMUP; i++, t += 20) {
        starts += shake_step(&s, t, i % 2 ? 3.0f : 0, 0, i % 3 ? 0 : 2.0f) == SHAKE_START;
    }
    CHECK(starts == 0);

    // En reposo (gravedad en z, con ruido pequeño): nada
    for (int i = 0; i < 500; i++, t += 20) {
        shake_event_t e = shake_step(&s, t, 0.01f * (i % 3), 0, 1.0f);
        starts += e == SHAKE_START;
    }
    CHECK(starts == 0);

    // Golpe en la mesa: dos muestras muy fuertes y nada más
    shake_step(&s, t += 20, 0, 0, 3.5f);
    shake_step(&s, t += 20, 0, 0, -1.0f);
    for (int i = 0; i < 100; i++) {
        starts += shake_step(&s, t += 20, 0, 0, 1.0f) == SHAKE_START;
    }
    CHECK(starts == 0);

    // Tres golpes seguidos (dentro de 300 ms pero pocas muestras): tampoco
    for (int k = 0; k < 3; k++) {
        starts += shake_step(&s, t += 20, 0, 0, 3.0f) == SHAKE_START;
        for (int i = 0; i < 4; i++) starts += shake_step(&s, t += 20, 0, 0, 1.0f) == SHAKE_START;
    }
    for (int i = 0; i < 50; i++) starts += shake_step(&s, t += 20, 0, 0, 1.0f) == SHAKE_START;
    CHECK(starts == 0);

    // Agitado: 1 s de oscilación de ±1,5 g a ~5 Hz → empieza; al parar, termina
    uint32_t t_start = 0;
    for (int i = 0; i < 50; i++) {
        float x = 1.5f * sinf(2 * (float)M_PI * 5 * i * 0.02f);
        shake_event_t e = shake_step(&s, t += 20, x, 0, 1.0f);
        if (e == SHAKE_START) { starts++; t_start = t; }
    }
    CHECK(starts == 1);
    CHECK(t_start > 0);
    for (int i = 0; i < 60; i++) {
        ends += shake_step(&s, t += 20, 0, 0, 1.0f) == SHAKE_END;
    }
    CHECK(ends == 1);
}
