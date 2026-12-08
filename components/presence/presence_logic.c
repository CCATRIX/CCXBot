// CCXBot · presencia: lógica pura (SPEC-005, REQ-PRE-01..10)
#include "presence_logic.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

float pres_level_dbfs(const int16_t *s, size_t n)
{
    if (!n) return PRES_DB_MIN;
    double sum = 0;
    for (size_t i = 0; i < n; i++) {
        double v = s[i];
        sum += v * v;
    }
    double rms = sqrt(sum / (double)n) / 32768.0;
    if (rms <= 1e-5) return PRES_DB_MIN;
    float db = (float)(20.0 * log10(rms));
    return db < PRES_DB_MIN ? PRES_DB_MIN : db > 0 ? 0 : db;
}

// --- fondo: percentil de los niveles de cada segundo en los últimos 5 min ---

static int bin_of(float db)
{
    int b = (int)lroundf((db - PRES_DB_MIN) / PRES_BIN_DB);
    return b < 0 ? 0 : b >= PRES_BINS ? PRES_BINS - 1 : b;
}

void pres_floor_init(pres_floor_t *f, float initial_db)
{
    memset(f, 0, sizeof(*f));
    f->initial = initial_db < PRES_DB_MIN ? PRES_DB_MIN : initial_db > 0 ? 0 : initial_db;
}

void pres_floor_add(pres_floor_t *f, float db)
{
    f->sec_sum += db;
    if (++f->sec_n < 1000 / PRES_WINDOW_MS) return;
    uint8_t b = (uint8_t)bin_of(f->sec_sum / f->sec_n);
    f->sec_sum = 0;
    f->sec_n = 0;
    if (f->count == PRES_FLOOR_SECS) {
        f->hist[f->ring[f->head]]--;
    } else {
        f->count++;
    }
    f->ring[f->head] = b;
    f->hist[b]++;
    f->head = (f->head + 1) % PRES_FLOOR_SECS;
}

float pres_floor_get(const pres_floor_t *f)
{
    if (f->count < PRES_FLOOR_MIN_SECS) return f->initial;
    int want = (f->count * PRES_FLOOR_PCT + 99) / 100, acc = 0;
    for (int b = 0; b < PRES_BINS; b++) {
        acc += f->hist[b];
        if (acc >= want) return PRES_DB_MIN + b * PRES_BIN_DB;
    }
    return f->initial;
}

bool pres_floor_ready(const pres_floor_t *f)
{
    return f->count >= PRES_FLOOR_MIN_SECS;
}

bool pres_is_loud(float level_db, float floor_db, float margin_db)
{
    return level_db >= floor_db + margin_db && level_db >= PRES_ABS_MIN_DB;
}

bool pres_meter_step(pres_meter_t *m, bool loud, int wake_ms)
{
    m->ms += loud ? PRES_WINDOW_MS : -PRES_WINDOW_MS / 2;
    if (m->ms < 0) m->ms = 0;
    if (m->ms >= wake_ms) {
        m->ms = 0;
        return true;
    }
    return false;
}

// --- noche ---

bool pres_in_night(int from, int to, int m)
{
    if (from == to) return false;
    return from < to ? (m >= from && m < to) : (m >= from || m < to);
}

int pres_parse_hhmm(const char *s)
{
    if (!s || !isdigit((unsigned char)s[0])) return -1;
    char *e;
    long h = strtol(s, &e, 10);
    if (*e != ':' || !isdigit((unsigned char)e[1])) return -1;
    const char *mm = e + 1;
    long m = strtol(mm, &e, 10);
    if (*e || e - mm != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return (int)(h * 60 + m);
}

bool pres_notify_shows(int prio, bool night)
{
    return !night || prio >= 1;
}

bool pres_notify_sounds(int prio, bool night)
{
    return !night || prio >= 2;
}

// --- estado de la pantalla ---

const char *pres_cause_name(pres_cause_t c)
{
    static const char *const N[PRES_CAUSE_COUNT] = {"-", "touch", "button", "sound", "motion", "notification",
                                                    "night end", "idle", "night", "console", "pomodoro"};
    return c < PRES_CAUSE_COUNT ? N[c] : "?";
}

void pres_sm_init(pres_sm_t *s, const pres_sm_cfg_t *cfg, uint32_t now)
{
    memset(s, 0, sizeof(*s));
    s->cfg = *cfg;
    s->last_presence = now;
}

static pres_change_t turn(pres_sm_t *s, bool on, pres_cause_t cause)
{
    if (s->off == !on) return PRES_NO_CHANGE;
    s->off = !on;
    s->cause = cause;
    if (on) {
        s->wakes++;
    } else {
        s->offs++;
    }
    return on ? PRES_TURN_ON : PRES_TURN_OFF;
}

pres_change_t pres_sm_presence(pres_sm_t *s, pres_cause_t cause, uint32_t now)
{
    if (cause == PRES_CAUSE_SOUND && (!s->off || s->was_night)) {
        // REQ-PRE-04b: el sonido despierta, pero no mantiene encendida (la tele no cuenta).
        // REQ-PRE-04c: de noche (según el último tick) tampoco despierta.
        return PRES_NO_CHANGE;
    }
    s->last_presence = now;
    return turn(s, true, cause);
}

pres_change_t pres_sm_tick(pres_sm_t *s, uint32_t now, bool night)
{
    bool night_end = s->was_night && !night;
    s->was_night = night;
    if (night_end) {
        // REQ-PRE-09: al terminar la noche se enciende aunque no haya nadie, y el reposo empieza de cero
        s->last_presence = now;
        return turn(s, true, PRES_CAUSE_NIGHT_END);
    }
    if (!s->cfg.enabled) {
        return turn(s, true, PRES_CAUSE_CONSOLE);  // desactivado: nunca se queda apagada
    }
    if (!s->off) {
        uint32_t limit = night ? s->cfg.night_off_ms : s->cfg.day_off_ms;
        // Una presencia apuntada después de `now` (en el mismo ciclo) no puede dar un reposo negativo: con la resta
        // sin signo salía enorme y la pantalla se apagaba nada más encenderse (placa, 2026-12-07)
        int32_t idle = (int32_t)(now - s->last_presence);
        if (idle > 0 && (uint32_t)idle >= limit) {
            return turn(s, false, night ? PRES_CAUSE_NIGHT : PRES_CAUSE_IDLE);
        }
    }
    return PRES_NO_CHANGE;
}

pres_change_t pres_sm_force(pres_sm_t *s, bool on, uint32_t now)
{
    s->last_presence = now;
    return turn(s, on, PRES_CAUSE_CONSOLE);
}

// --- ajustes ---

void pres_cfg_defaults(pres_cfg_t *c)
{
    *c = (pres_cfg_t){
        .enabled = true,
        .off_min = 10,
        .night = true,
        .night_from = 0,
        .night_to = 7 * 60,
        .margin_db = 10,
        .wake_ms = 1500,
        .motion_mg = 100,
        .home_s = PRES_HOME_DEFAULT_S,
    };
}

static bool parse_bool(const char *v, bool *out)
{
    if (!strcmp(v, "on") || !strcmp(v, "1") || !strcmp(v, "yes")) {
        *out = true;
        return true;
    }
    if (!strcmp(v, "off") || !strcmp(v, "0") || !strcmp(v, "no")) {
        *out = false;
        return true;
    }
    return false;
}

static bool parse_int(const char *v, int lo, int hi, int *out)
{
    char *e;
    long n = strtol(v, &e, 10);
    if (e == v || *e || n < lo || n > hi) return false;
    *out = (int)n;
    return true;
}

bool pres_cfg_set(pres_cfg_t *c, const char *key, const char *v)
{
    if (!key || !v) return false;
    if (!strcmp(key, "enabled")) return parse_bool(v, &c->enabled);
    if (!strcmp(key, "night")) return parse_bool(v, &c->night);
    if (!strcmp(key, "off_min")) return parse_int(v, 1, 120, &c->off_min);
    if (!strcmp(key, "margin_db")) return parse_int(v, 4, 30, &c->margin_db);
    if (!strcmp(key, "wake_ms")) return parse_int(v, 500, 5000, &c->wake_ms);
    if (!strcmp(key, "motion_mg")) return parse_int(v, 30, 500, &c->motion_mg);
    if (!strcmp(key, "home_s")) {
        int n;
        if (!parse_int(v, 0, 600, &n) || (n > 0 && n < 15)) return false;
        c->home_s = n;
        return true;
    }
    if (!strcmp(key, "night_from") || !strcmp(key, "night_to")) {
        int m = pres_parse_hhmm(v);
        if (m < 0) return false;
        *(key[6] == 'f' ? &c->night_from : &c->night_to) = m;
        return true;
    }
    return false;
}

int pres_cfg_sanitize(pres_cfg_t *c)
{
    pres_cfg_t d;
    pres_cfg_defaults(&d);
    int n = 0;
#define FIX(f, lo, hi) \
    if (c->f < (lo) || c->f > (hi)) { c->f = d.f; n++; }
    FIX(off_min, 1, 120)
    FIX(night_from, 0, 24 * 60 - 1)
    FIX(night_to, 0, 24 * 60 - 1)
    FIX(margin_db, 4, 30)
    FIX(wake_ms, 500, 5000)
    FIX(motion_mg, 30, 500)
    FIX(home_s, 0, 600)
    if (c->home_s > 0 && c->home_s < 15) { c->home_s = d.home_s; n++; }
#undef FIX
    return n;
}

bool pres_nav_return(uint32_t inactive_ms, int home_s, bool on_face, bool exempt)
{
    return home_s > 0 && !on_face && !exempt && inactive_ms >= (uint32_t)home_s * 1000u;
}
