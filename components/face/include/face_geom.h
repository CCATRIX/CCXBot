// CCXBot · geometría de las expresiones de la cara (REQ-CAR-02, REQ-CAR-03)
// Lógica pura: sin LVGL ni FreeRTOS. La misma tabla la dibujan el firmware (main/ui/ui_face.c) y la hoja de
// expresiones del host (tools/facesheet.py), para que lo aprobado sea lo que se ve.
#pragma once
#include <stdbool.h>

#define FACE_SIZE 466  // pantalla redonda de 466×466

typedef enum {
    FACE_NEUTRAL = 0,
    FACE_BLINK,      // ojos cerrados a mitad de parpadeo (el parpadeo es neutral → blink → neutral)
    FACE_SLEEPY,
    FACE_BORED,
    FACE_SURPRISED,
    FACE_SAD,
    FACE_HAPPY,
    FACE_DIZZY,
    FACE_FOCUSED,    // concentrada durante el trabajo del pomodoro (SPEC-007, REQ-POM-11)
    FACE_COUNT
} face_expr_t;

// Un ojo, descrito para el ojo IZQUIERDO de la pantalla; el derecho es su reflejo (face_eye_mirror).
// Coordenadas en píxeles relativas al centro del ojo en reposo.
typedef struct {
    float dx, dy;        // desplazamiento del ojo
    float w, h;          // tamaño del óvalo (rectángulo redondeado)
    float radius;        // radio de las esquinas (min(w,h)/2 = óvalo completo)
    float lid;           // párpado superior: fracción de la altura tapada desde arriba (0..1)
    float lid_angle;     // inclinación del párpado en grados; positivo = baja hacia el exterior de la cara
    float cut;           // corte inferior en media luna (feliz): fracción de la altura que queda visible (0 = sin corte)
    float glint;         // diámetro del reflejo blanco (0 = sin reflejo)
    float glint_dx, glint_dy;  // posición del reflejo respecto al centro del ojo
    float spiral;        // 0..1: opacidad de la espiral (mareado); el óvalo se atenúa en sentido contrario
} face_eye_t;

typedef struct {
    face_eye_t eye;      // ojo izquierdo; el derecho se obtiene por reflejo
    float sep;           // distancia entre los centros de los dos ojos
    float cy;            // altura del centro de los ojos en la pantalla
    float look_x, look_y;    // mirada: desplazamiento común de los dos ojos (no se refleja)
    float glint_x, glint_y;  // mirada: desplazamiento común de los reflejos dentro del ojo
} face_geom_t;

// Geometría de una expresión (tabla fija).
const face_geom_t *face_geom(face_expr_t e);
const char *face_expr_name(face_expr_t e);
// Expresión por nombre (consola), o -1.
int face_expr_from_name(const char *name);
// Interpolación lineal entre dos geometrías, t en 0..1 (REQ-CAR-03).
void face_geom_lerp(const face_geom_t *a, const face_geom_t *b, float t, face_geom_t *out);
// Duración de la transición hacia una expresión, en ms (150–300, REQ-CAR-03).
int face_transition_ms(face_expr_t to);
// Mirada (REQ-CAR-08): gx y gy en -1..1 (izquierda/derecha, arriba/abajo). Desplaza el ojo y, algo más, el reflejo
// dentro del ojo en la misma dirección: el reflejo hace de pupila y da la sensación de girar la vista.
void face_apply_gaze(face_geom_t *g, float gx, float gy);
// Ojo derecho a partir del izquierdo: refleja posición horizontal, ángulo del párpado y reflejo.
void face_eye_mirror(const face_eye_t *left, face_eye_t *right);
