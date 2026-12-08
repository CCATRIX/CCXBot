// CCXBot · presencia: nivel de sonido, ruido de fondo, sonido sostenido, franja nocturna y estado de la pantalla
// (SPEC-005, REQ-PRE-01..10). Lógica pura, sin ESP-IDF, con tests en host.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PRES_WINDOW_MS     100     // ventana de nivel (REQ-PRE-04)
#define PRES_DB_MIN        (-100.0f)
#define PRES_BIN_DB        0.5f
#define PRES_BINS          200     // -100..0 dBFS en pasos de 0,5 dB
#define PRES_FLOOR_SECS    300     // el fondo mira los últimos 5 min (un nivel por segundo)
#define PRES_FLOOR_MIN_SECS 5      // hasta tener 5 s de datos se usa el fondo inicial (con 30 s, al arrancar
                                   // en una sala más ruidosa que el fondo guardado hubo falsos despertares)
#define PRES_FLOOR_PCT     20      // percentil del fondo
#define PRES_FLOOR_DEFAULT (-60.0f)
#define PRES_ABS_MIN_DB    (-62.0f) // por debajo, nada es «fuerte» aunque el fondo sea muy bajo
#define PRES_SPEAKER_TAIL_MS 300   // tras sonar el altavoz, se ignora el micrófono (REQ-PRE-05b)

// --- nivel y fondo (REQ-PRE-04) ---

// Nivel RMS de una ventana en dBFS (−100 como mínimo).
float pres_level_dbfs(const int16_t *s, size_t n);

typedef struct {
    uint8_t ring[PRES_FLOOR_SECS];  // nivel medio de cada segundo, como índice de PRES_BINS
    uint16_t hist[PRES_BINS];
    int count, head;
    float sec_sum;
    int sec_n;
    float initial;
} pres_floor_t;

void pres_floor_init(pres_floor_t *f, float initial_db);
// Añade el nivel de una ventana de 100 ms.
void pres_floor_add(pres_floor_t *f, float db);
float pres_floor_get(const pres_floor_t *f);
// Ya hay datos propios (PRES_FLOOR_MIN_SECS): hasta entonces el medidor no cuenta (falsos despertares al arrancar).
bool pres_floor_ready(const pres_floor_t *f);

// Una ventana es «fuerte» si supera el fondo en margin_db y el mínimo absoluto.
bool pres_is_loud(float level_db, float floor_db, float margin_db);

// Medidor de sonido sostenido: +100 ms por ventana fuerte, −50 ms por ventana en silencio. true al llegar a wake_ms
// (y se vacía).
typedef struct {
    int ms;
} pres_meter_t;
bool pres_meter_step(pres_meter_t *m, bool loud, int wake_ms);

// --- franja nocturna (REQ-PRE-08) ---

// from y to en minutos desde medianoche; la franja puede cruzar la medianoche. from == to: sin franja.
bool pres_in_night(int from_min, int to_min, int minute_of_day);
// «HH:MM» → minutos; -1 si no es válido.
int pres_parse_hhmm(const char *s);

// --- notificaciones de noche (REQ-PRE-07, REQ-PRE-08); prio: 0 información, 1 aviso, 2 urgente ---
bool pres_notify_shows(int prio, bool night);   // banner, reacción y despertar
bool pres_notify_sounds(int prio, bool night);  // tono

// --- estado de la pantalla (REQ-PRE-01..03, REQ-PRE-08, REQ-PRE-09) ---

typedef enum {
    PRES_CAUSE_NONE = 0,
    PRES_CAUSE_TOUCH,
    PRES_CAUSE_BUTTON,
    PRES_CAUSE_SOUND,
    PRES_CAUSE_MOTION,
    PRES_CAUSE_NOTIFY,
    PRES_CAUSE_NIGHT_END,
    PRES_CAUSE_IDLE,       // apagado por inactividad de día
    PRES_CAUSE_NIGHT,      // apagado de noche
    PRES_CAUSE_CONSOLE,
    PRES_CAUSE_POMODORO,   // cambio de fase del pomodoro (SPEC-007, REQ-POM-13)
    PRES_CAUSE_COUNT
} pres_cause_t;

const char *pres_cause_name(pres_cause_t c);

typedef enum { PRES_NO_CHANGE = 0, PRES_TURN_OFF, PRES_TURN_ON } pres_change_t;

typedef struct {
    bool enabled;
    uint32_t day_off_ms;    // reposo hasta apagar de día: sleepy (15 min) + off_min (10)
    uint32_t night_off_ms;  // de noche: 2 min
} pres_sm_cfg_t;

typedef struct {
    pres_sm_cfg_t cfg;
    bool off;
    bool was_night;
    uint32_t last_presence;
    pres_cause_t cause;     // causa del último cambio
    uint32_t offs, wakes;
} pres_sm_t;

void pres_sm_init(pres_sm_t *s, const pres_sm_cfg_t *cfg, uint32_t now);
// Presencia (toque, botón, sonido, movimiento, notificación): reinicia el reposo. PRES_TURN_ON si enciende.
// Presencia: enciende y reinicia el reposo. El sonido solo cuenta con la pantalla apagada (REQ-PRE-04b) y fuera
// de la franja nocturna del último tick (REQ-PRE-04c).
pres_change_t pres_sm_presence(pres_sm_t *s, pres_cause_t cause, uint32_t now);
// night: dentro de la franja, con la franja activada y hora válida. Decide si apagar o encender.
pres_change_t pres_sm_tick(pres_sm_t *s, uint32_t now, bool night);
// Fuerza el estado (consola). Devuelve el cambio, si lo hay.
pres_change_t pres_sm_force(pres_sm_t *s, bool on, uint32_t now);

// --- volver a la cara (SPEC-008, REQ-NAV-01, REQ-NAV-02) ---

#define PRES_HOME_DEFAULT_S 60
// ¿Hay que volver a la cara? inactive_ms: tiempo sin tocar la pantalla; exempt: configuración de red o pomodoro en curso.
bool pres_nav_return(uint32_t inactive_ms, int home_s, bool on_face, bool exempt);

// --- ajustes (REQ-PRE-10) ---

typedef struct {
    bool enabled;
    int off_min;        // minutos en sleepy hasta apagar, 1..120
    bool night;
    int night_from;     // minutos desde medianoche
    int night_to;
    int margin_db;      // 4..30
    int wake_ms;        // 500..5000
    int motion_mg;      // 30..500
    int home_s;         // SPEC-008: s sin tocar hasta volver a la cara; 0 = nunca, 15..600
} pres_cfg_t;

void pres_cfg_defaults(pres_cfg_t *c);
// Cambia un ajuste por su clave y un texto («on»/«off», número o HH:MM). false si la clave o el valor no valen.
bool pres_cfg_set(pres_cfg_t *c, const char *key, const char *value);
// Corrige los valores fuera de rango a su valor por defecto; devuelve cuántos corrigió.
int pres_cfg_sanitize(pres_cfg_t *c);
