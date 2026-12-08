// CCXBot · comportamiento de la cara (REQ-CAR-07..11, REQ-CAR-15, REQ-CAR-16)
// Máquina de estados pura: recibe el tiempo (ms) y los eventos y decide expresión, mirada, desplazamiento y atenuado.
// Sin LVGL ni FreeRTOS, con tests en host. La interfaz solo dibuja lo que decide.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "face_anim.h"
#include "face_geom.h"

typedef enum {
    FACE_EV_TOUCH = 0,     // toque corto en la cara → feliz
    FACE_EV_INTERACTION,   // cualquier otra interacción (deslizar, botón): reinicia el reposo, sin reacción
    FACE_EV_SHAKE_START,   // empieza el agitado → mareado
    FACE_EV_SHAKE_END,     // termina el agitado (mareado 3 s más)
    FACE_EV_NOTIFY_INFO,
    FACE_EV_NOTIFY_WARNING,
    FACE_EV_NOTIFY_URGENT,
    FACE_EV_BATTERY_LOW,
} face_event_t;

typedef struct {
    // Tiempos configurables (para las pruebas se pueden acortar)
    uint32_t bored_after_ms;     // 5 min (REQ-CAR-09)
    uint32_t sleepy_after_ms;    // 15 min
    uint32_t shift_every_ms;     // 2 min (REQ-CAR-15)

    uint32_t rng;
    uint32_t last_activity;
    face_expr_t temp_expr;       // reacción temporal o face_set; FACE_COUNT = ninguna
    uint32_t temp_until;
    face_expr_t after_temp;      // expresión que sigue (p. ej., sorprendido → triste con urgente); FACE_COUNT = ninguna
    bool forced;                 // face_set sin duración: fija hasta face auto
    bool shaking;
    uint32_t dizzy_until;
    bool urgent_sad;             // urgente sin leer: triste después de la sorpresa
    uint32_t blink_start;        // inicio del parpadeo en curso (0 = ninguno)
    bool blink_twice;
    uint32_t next_blink;
    uint32_t next_gaze;
    float gaze_x, gaze_y;
    uint32_t next_shift;
    int8_t shift_x, shift_y;
    bool was_sleepy;
    face_quirk_t quirk;          // gesto en curso (enmienda 1)
    uint32_t quirk_start;
    uint32_t next_quirk;
    bool focus;                  // pomodoro de trabajo en marcha (SPEC-007, REQ-POM-11)
} face_brain_t;

typedef struct {
    face_expr_t expr;            // expresión que debe verse
    float gaze_x, gaze_y;        // -1..1
    int shift_x, shift_y;        // desplazamiento de toda la cara en px (protección AMOLED)
    bool dim;                    // brillo al 30 % (dormido, REQ-CAR-16)
    face_quirk_t quirk;          // gesto en curso y tiempo desde que empezó
    uint32_t quirk_ms;
} face_out_t;

#define FACE_BLINK_CLOSE_MS 75
#define FACE_BLINK_MS       (2 * FACE_BLINK_CLOSE_MS)

void face_brain_init(face_brain_t *b, uint32_t now, uint32_t seed);
void face_brain_event(face_brain_t *b, face_event_t ev, uint32_t now);
// Fija una expresión (REQ-CAR-11): duración 0 = hasta face_brain_auto.
void face_brain_set(face_brain_t *b, face_expr_t e, uint32_t duration_ms, uint32_t now);
void face_brain_auto(face_brain_t *b, uint32_t now);
// Concentración (REQ-POM-11): expresión base «focused», sin aburrirse ni dormirse, sin gestos y con poca mirada.
void face_brain_focus(face_brain_t *b, bool on, uint32_t now);
// Lanza un gesto ya (consola de pruebas).
void face_brain_quirk(face_brain_t *b, face_quirk_t q, uint32_t now);
// urgent_unread: hay alguna urgente sin leer (REQ-CAR-10).
void face_brain_tick(face_brain_t *b, uint32_t now, bool urgent_unread, face_out_t *out);
