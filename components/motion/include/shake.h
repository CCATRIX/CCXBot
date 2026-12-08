// CCXBot · detector de agitado (REQ-CAR-12) y de «movida» (REQ-PRE-06). Lógica pura, con tests en host.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { SHAKE_NONE = 0, SHAKE_START, SHAKE_END } shake_event_t;

typedef struct {
    float lp[3];          // gravedad estimada (paso bajo)
    int warmup;           // muestras iniciales que solo ajustan la gravedad
    bool shaking;
    uint32_t burst_start, burst_last;
    int burst_count;
    // «Movida» (REQ-PRE-06): la placa se coge o se mueve. Umbral en g y última detección.
    float move_g;
    uint32_t move_last;
    bool moved;           // detectada en la última muestra (la lee quien llama)
    float dev;            // desviación de la última muestra respecto a la gravedad, en g
} shake_t;

#define SHAKE_DEV_G        0.5f   // desviación respecto a la gravedad que cuenta como «movimiento fuerte»
#define SHAKE_MIN_SAMPLES  6      // muestras fuertes necesarias…
#define SHAKE_MIN_MS       300    // …repartidas en al menos 300 ms (un golpe dura mucho menos)
#define SHAKE_GAP_MS       200    // una pausa mayor empieza una ráfaga nueva
#define SHAKE_END_MS       700    // sin movimiento fuerte este tiempo: termina el agitado
#define SHAKE_WARMUP       25
#define MOVE_G_DEFAULT     0.10f  // cogerla: 0,14–0,33 g; golpe en la mesa: ~0,07 g (REQ-PRE-06)
#define MOVE_REFRACTORY_MS 1000   // como mucho una «movida» por segundo     // ~0,5 s: las primeras lecturas tras configurar el IMU no son estables

void shake_init(shake_t *s);
// Tras la muestra, s->moved dice si hubo «movida» y s->dev la desviación (REQ-PRE-06).
// Una muestra del acelerómetro en g, con su instante en ms.
shake_event_t shake_step(shake_t *s, uint32_t now_ms, float ax, float ay, float az);
