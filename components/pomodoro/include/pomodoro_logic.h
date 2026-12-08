// CCXBot · pomodoro: máquina de estados pura (SPEC-007, REQ-POM-01..06, REQ-POM-17, REQ-POM-18)
// Sin LVGL ni FreeRTOS, con tests en host. Recibe el tiempo monotónico (ms) y las órdenes; la interfaz solo dibuja.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    POM_IDLE = 0,     // parado: «Ready?»
    POM_WORK,
    POM_SHORT_BREAK,
    POM_LONG_BREAK,
    POM_PHASE_COUNT
} pom_phase_t;

// Lo que ha pasado en una llamada (para la cara, el sonido y la pantalla)
typedef enum {
    POM_EV_NONE = 0,
    POM_EV_STARTED,       // empieza un pomodoro de trabajo
    POM_EV_WORK_DONE,     // trabajo completado (cuenta) → descanso corto
    POM_EV_CYCLE_DONE,    // trabajo completado y fin del ciclo (cuenta) → descanso largo
    POM_EV_BREAK_DONE,    // fin del descanso → espera el siguiente trabajo
    POM_EV_SKIPPED,       // fase saltada (un trabajo saltado no cuenta)
    POM_EV_STOPPED,       // parado (no cuenta)
    POM_EV_ABANDONED,     // pausa de trabajo demasiado larga: anulado (REQ-POM-04)
} pom_event_t;

#define POM_PAUSE_MAX_MS (10 * 60 * 1000)  // REQ-POM-04

typedef struct {
    int work_min, short_min, long_min;  // REQ-POM-17
    int cycle;
    bool sound;
} pom_cfg_t;

typedef struct {
    uint32_t dur[POM_PHASE_COUNT];  // duración de cada fase en ms (de los ajustes o del modo de prueba)
    int cycle;
    pom_phase_t phase;
    bool paused;
    uint32_t end;        // fin de la fase en marcha (ms monotónicos)
    uint32_t left;       // tiempo restante congelado en pausa
    uint32_t paused_at;
    int index;           // pomodoro del ciclo: 1..cycle (el que está en marcha o el siguiente)
    int today;           // completados hoy (REQ-POM-18)
    int32_t day;         // fecha local del contador (AAAAMMDD; 0 = desconocida)
} pom_t;

void pom_cfg_defaults(pom_cfg_t *c);
// Corrige valores fuera de rango; devuelve cuántos corrigió.
int pom_cfg_sanitize(pom_cfg_t *c);
// Ajuste por nombre (consola): work_min 5-90, short_min 1-30, long_min 5-60, cycle 2-8, sound on|off.
bool pom_cfg_set(pom_cfg_t *c, const char *key, const char *value);

void pom_init(pom_t *p, const pom_cfg_t *c);
// Duraciones en ms (ajustes o prueba). Una fase en marcha conserva su fin.
void pom_set_durations(pom_t *p, uint32_t work_ms, uint32_t short_ms, uint32_t long_ms, int cycle);
void pom_apply_cfg(pom_t *p, const pom_cfg_t *c);

// Órdenes. Devuelven el evento que causan (POM_EV_NONE si no aplican).
pom_event_t pom_start(pom_t *p, uint32_t now);    // desde parado: empieza un trabajo
pom_event_t pom_toggle(pom_t *p, uint32_t now);   // toque: empezar, pausar o reanudar
void pom_pause(pom_t *p, uint32_t now);
void pom_resume(pom_t *p, uint32_t now);
pom_event_t pom_stop(pom_t *p);
pom_event_t pom_skip(pom_t *p, uint32_t now);
// Avance del tiempo: fin de fase o anulación por pausa larga.
pom_event_t pom_tick(pom_t *p, uint32_t now);

// Contador del día: con una fecha válida distinta de la guardada, vuelve a 0. Devuelve true si cambió.
bool pom_day(pom_t *p, int32_t day);

uint32_t pom_remaining(const pom_t *p, uint32_t now);
// Fracción que queda de la fase (1 al empezar, 0 al acabar; 0 parado).
float pom_fraction_left(const pom_t *p, uint32_t now);
// En marcha (fase distinta de parado y sin pausa)
bool pom_running(const pom_t *p);
// Trabajo en marcha: la cara se concentra, la pantalla no se apaga y las notificaciones esperan (REQ-POM-11, 14, 15)
bool pom_focus(const pom_t *p);
const char *pom_phase_name(pom_phase_t ph);
const char *pom_event_name(pom_event_t ev);
