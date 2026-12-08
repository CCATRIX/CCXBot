// CCXBot · los ojos se deslizan al inclinar la placa (SPEC-004, enmienda 3: REQ-CAR-20..22)
// Lógica pura, con tests en host. Idea tomada de deskbot (Apache-2.0, docs/referencias.md); implementación propia.
// Recibe la aceleración del QMI8658 (g, ejes del sensor) y devuelve el desplazamiento de los ojos en px de pantalla.
#pragma once
#include <stdbool.h>

#define FACE_TILT_DEADZONE_DEG 1.5f   // REQ-CAR-20: el pulso o la mesa no mueven los ojos
#define FACE_TILT_GAIN_PX      6.0f   // px por grado
#define FACE_TILT_MAX_PX       60.0f
#define FACE_TILT_STILL_DEG    1.2f   // «quieta»: la dirección de la gravedad no cambia más que esto…
#define FACE_TILT_STILL_S      3.0f   // …durante este tiempo: nueva posición de reposo
#define FACE_TILT_REBASE_TAU   0.4f   // s: vuelta suave al centro al tomar la nueva posición de reposo
#define FACE_TILT_LP_TAU       0.05f  // s: filtro de la aceleración
#define FACE_TILT_K            150.0f // muelle: ω ≈ 12 rad/s (llega en ~0,3 s)…
#define FACE_TILT_ZETA         0.85f  // …casi crítico: rebasa < 1 %

// Ejes del sensor → ejes de la pantalla (x a la derecha, y hacia abajo), según cómo va montado el QMI8658 y el giro
// de la pantalla (REQ-CAR-19). Se fija en la placa con `face tilt` y se puede cambiar por consola.
typedef struct {
    int x_axis, y_axis;  // índice del eje del sensor (0, 1, 2) que corresponde a x e y de la pantalla
    int x_sign, y_sign;  // +1 o -1
} face_tilt_map_t;

typedef struct {
    bool init;
    float u[3];          // gravedad filtrada (unitaria, ejes del sensor)
    float b[3];          // posición de reposo
    float anchor[3];     // referencia para saber si está quieta
    float still_s;
    bool rebasing;
    float tx, ty;        // inclinación respecto al reposo, en grados de pantalla
    float ox, oy, vx, vy;// desplazamiento de los ojos (px) y su velocidad
    float drift;         // 0..1: cuánto se deja la mirada aleatoria (1 = toda)
} face_tilt_t;

void face_tilt_init(face_tilt_t *t);
// Avanza dt segundos con la última aceleración (g). enabled = false: los ojos vuelven al centro (mareado, apagado
// por consola). Devuelve el desplazamiento en px.
void face_tilt_step(face_tilt_t *t, float dt, const float acc[3], const face_tilt_map_t *map, bool enabled,
                    float *ox, float *oy);
