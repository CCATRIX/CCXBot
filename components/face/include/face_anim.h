// CCXBot · vida de los ojos (REQ-CAR-08, enmienda 1 de la SPEC-004)
// Lógica pura, con tests en host. Sobre la geometría simétrica de cada expresión (face_geom), cada ojo recibe su
// propia «pose»: se mueve entero (no solo el reflejo) con un muelle que se pasa un poco y rebota, el ojo que va
// detrás sigue al primero con un pequeño retardo, el ojo del lado hacia el que mira crece (perspectiva), al mirar
// abajo baja el párpado, se estira con la velocidad, respira y, de vez en cuando, hace un gesto.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "face_geom.h"

typedef enum {
    FACE_QUIRK_NONE = 0,
    FACE_QUIRK_WINK_L,     // guiño del ojo izquierdo (de la pantalla)
    FACE_QUIRK_WINK_R,
    FACE_QUIRK_CURIOUS_L,  // ojo izquierdo muy abierto y el derecho entornado: «¿y eso?»
    FACE_QUIRK_CURIOUS_R,
    FACE_QUIRK_HOP,        // saltito de alegría (dos botes)
    FACE_QUIRK_SCAN,       // mira a un lado, al otro y vuelve (lo mueve la mirada, face_brain)
    FACE_QUIRK_COUNT
} face_quirk_t;

#define FACE_QUIRK_WINK_MS    420
#define FACE_QUIRK_CURIOUS_MS 1800
#define FACE_QUIRK_HOP_MS     700
#define FACE_QUIRK_SCAN_MS    1500

// Pose de un ojo: se suma a la geometría de la expresión
typedef struct {
    float dx, dy;            // desplazamiento del ojo (px)
    float sx, sy;            // escala del óvalo (1 = la de la expresión)
    float lid;               // párpado superior añadido (0..1)
    float glint_x, glint_y;  // desplazamiento del reflejo dentro del ojo (px): hace de pupila
} face_eye_pose_t;

typedef struct {
    float p, v;  // posición (unidades de mirada, -1..1) y velocidad (unidades/s)
} face_spring_t;

typedef struct {
    face_spring_t x[2], y[2];   // [0] ojo izquierdo, [1] derecho
    float tx[2], ty[2];         // objetivo de cada ojo
    float last_gx, last_gy;     // última mirada recibida
    float pend_x, pend_y;       // objetivo que espera el ojo que va detrás
    int pend_eye;               // -1 = ninguno
    uint32_t pend_at;
    uint32_t breath_ms;         // fase de la respiración
    uint32_t rng;
    uint32_t next_micro;        // próximo micromovimiento
    float micro_x, micro_y;
    uint32_t last_now;
    bool init;
} face_anim_t;

#define FACE_LAG_MS       45     // retardo del ojo que va detrás
#define FACE_GAZE_EYE_X   34.0f  // recorrido del ojo entero con la mirada (px)
#define FACE_GAZE_EYE_Y   22.0f
#define FACE_GAZE_GLINT_X 24.0f  // recorrido añadido del reflejo dentro del ojo
#define FACE_GAZE_GLINT_Y 14.0f

void face_anim_init(face_anim_t *a, uint32_t now, uint32_t seed);
// Avanza la animación hasta `now` hacia la mirada (gx, gy) y calcula la pose de cada ojo. `quirk_ms` es el tiempo
// desde que empezó el gesto `quirk`. `lively` = false (mareado, dormido) apaga los micromovimientos y gestos.
void face_anim_step(face_anim_t *a, uint32_t now, float gx, float gy, face_quirk_t quirk, uint32_t quirk_ms,
                    bool lively, bool sleepy, face_eye_pose_t pose[2]);

// Sin estado (hoja de expresiones y tests): pose de un ojo (side -1 izquierdo, +1 derecho) mirando a (gx, gy) con
// velocidad (vx, vy) en unidades/s, más el gesto en el instante t_ms (0 = sin gesto).
void face_pose_eye(int side, float gx, float gy, float vx, float vy, face_eye_pose_t *p);
void face_quirk_apply(face_quirk_t q, uint32_t t_ms, int side, face_eye_pose_t *p);
const char *face_quirk_name(face_quirk_t q);

// Ojo tal como se dibuja: expresión (ya reflejada para el derecho) + mirada común + pose propia + desplazamiento
// AMOLED. Lo usan el firmware (ui_face.c) y la hoja (tools/facedump.c), para que se vea lo mismo.
typedef struct {
    float cx, cy;            // centro en la pantalla
    float w, h, radius;
    float lid, lid_angle, cut;
    float glint, glint_dx, glint_dy;  // reflejo: diámetro y centro respecto al centro del ojo
    float spiral;            // 0..1
} face_drawn_eye_t;

void face_eye_compose(const face_geom_t *g, int side, const face_eye_t *e, const face_eye_pose_t *p, int shift_x,
                      int shift_y, face_drawn_eye_t *out);
#define FACE_EDGE_MARGIN 6.0f  // separación mínima con el borde de la pantalla redonda (px)
// Cuánto se sale el ojo del círculo de radio `limit` alrededor del centro de la pantalla (≤ 0: cabe).
float face_eye_overflow(const face_drawn_eye_t *d, float limit);
