// CCXBot · pomodoro: máquina de estados pura (SPEC-007, REQ-POM-01..06, REQ-POM-17, REQ-POM-18)
#include "pomodoro_logic.h"

#include <stdlib.h>
#include <string.h>

static bool reached(uint32_t now, uint32_t t)
{
    return (int32_t)(now - t) >= 0;  // a prueba del desbordamiento del contador de ms
}

void pom_cfg_defaults(pom_cfg_t *c)
{
    c->work_min = 25;
    c->short_min = 5;
    c->long_min = 15;
    c->cycle = 4;
    c->sound = true;
}

static int fix(int *v, int lo, int hi, int def)
{
    if (*v < lo || *v > hi) {
        *v = def;
        return 1;
    }
    return 0;
}

int pom_cfg_sanitize(pom_cfg_t *c)
{
    pom_cfg_t d;
    pom_cfg_defaults(&d);
    return fix(&c->work_min, 5, 90, d.work_min) + fix(&c->short_min, 1, 30, d.short_min) +
           fix(&c->long_min, 5, 60, d.long_min) + fix(&c->cycle, 2, 8, d.cycle);
}

static bool parse_int(const char *s, int lo, int hi, int *out)
{
    if (!s || !*s) return false;
    char *end;
    long v = strtol(s, &end, 10);
    if (*end || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

bool pom_cfg_set(pom_cfg_t *c, const char *key, const char *value)
{
    if (!key || !value) return false;
    if (!strcmp(key, "work_min")) return parse_int(value, 5, 90, &c->work_min);
    if (!strcmp(key, "short_min")) return parse_int(value, 1, 30, &c->short_min);
    if (!strcmp(key, "long_min")) return parse_int(value, 5, 60, &c->long_min);
    if (!strcmp(key, "cycle")) return parse_int(value, 2, 8, &c->cycle);
    if (!strcmp(key, "sound")) {
        if (!strcmp(value, "on")) c->sound = true;
        else if (!strcmp(value, "off")) c->sound = false;
        else return false;
        return true;
    }
    return false;
}

void pom_set_durations(pom_t *p, uint32_t work_ms, uint32_t short_ms, uint32_t long_ms, int cycle)
{
    p->dur[POM_IDLE] = 0;
    p->dur[POM_WORK] = work_ms;
    p->dur[POM_SHORT_BREAK] = short_ms;
    p->dur[POM_LONG_BREAK] = long_ms;
    p->cycle = cycle < 1 ? 1 : cycle;
    if (p->index > p->cycle) {
        p->index = p->cycle;
    }
}

void pom_apply_cfg(pom_t *p, const pom_cfg_t *c)
{
    pom_set_durations(p, (uint32_t)c->work_min * 60000u, (uint32_t)c->short_min * 60000u,
                      (uint32_t)c->long_min * 60000u, c->cycle);
}

void pom_init(pom_t *p, const pom_cfg_t *c)
{
    memset(p, 0, sizeof(*p));
    p->phase = POM_IDLE;
    p->index = 1;
    pom_apply_cfg(p, c);
}

static void enter(pom_t *p, pom_phase_t ph, uint32_t now)
{
    p->phase = ph;
    p->paused = false;
    p->end = now + p->dur[ph];
}

static void to_idle(pom_t *p)
{
    p->phase = POM_IDLE;
    p->paused = false;
}

pom_event_t pom_start(pom_t *p, uint32_t now)
{
    if (p->phase != POM_IDLE) return POM_EV_NONE;
    enter(p, POM_WORK, now);
    return POM_EV_STARTED;
}

void pom_pause(pom_t *p, uint32_t now)
{
    if (p->phase == POM_IDLE || p->paused) return;
    p->left = pom_remaining(p, now);
    p->paused = true;
    p->paused_at = now;
}

void pom_resume(pom_t *p, uint32_t now)
{
    if (p->phase == POM_IDLE || !p->paused) return;
    p->paused = false;
    p->end = now + p->left;
}

pom_event_t pom_toggle(pom_t *p, uint32_t now)
{
    if (p->phase == POM_IDLE) return pom_start(p, now);
    if (p->paused) pom_resume(p, now);
    else pom_pause(p, now);
    return POM_EV_NONE;
}

pom_event_t pom_stop(pom_t *p)
{
    if (p->phase == POM_IDLE) return POM_EV_NONE;
    to_idle(p);  // el pomodoro en curso no cuenta (REQ-POM-05); el ciclo sigue donde estaba
    return POM_EV_STOPPED;
}

// Fin de un trabajo (completado o saltado): empieza el descanso solo (REQ-POM-03)
static bool work_to_break(pom_t *p, uint32_t now)
{
    bool cycle_end = p->index >= p->cycle;
    enter(p, cycle_end ? POM_LONG_BREAK : POM_SHORT_BREAK, now);
    return cycle_end;
}

// Fin de un descanso: el trabajo siguiente espera un toque (REQ-POM-03)
static void break_to_idle(pom_t *p)
{
    p->index = p->phase == POM_LONG_BREAK ? 1 : p->index + 1;
    to_idle(p);
}

pom_event_t pom_skip(pom_t *p, uint32_t now)
{
    switch (p->phase) {
    case POM_WORK:
        work_to_break(p, now);  // saltado: no cuenta
        return POM_EV_SKIPPED;
    case POM_SHORT_BREAK:
    case POM_LONG_BREAK:
        break_to_idle(p);
        return POM_EV_SKIPPED;
    default:
        return POM_EV_NONE;
    }
}

pom_event_t pom_tick(pom_t *p, uint32_t now)
{
    if (p->phase == POM_IDLE) return POM_EV_NONE;
    if (p->paused) {
        if (p->phase == POM_WORK && now - p->paused_at >= POM_PAUSE_MAX_MS) {
            to_idle(p);  // REQ-POM-04: un pomodoro no se divide
            return POM_EV_ABANDONED;
        }
        return POM_EV_NONE;
    }
    if (!reached(now, p->end)) return POM_EV_NONE;
    uint32_t at = p->end;  // la fase siguiente empieza donde acabó esta, aunque el tick llegue tarde
    if (p->phase == POM_WORK) {
        p->today++;
        return work_to_break(p, at) ? POM_EV_CYCLE_DONE : POM_EV_WORK_DONE;
    }
    break_to_idle(p);
    return POM_EV_BREAK_DONE;
}

bool pom_day(pom_t *p, int32_t day)
{
    if (day <= 0 || day == p->day) return false;
    if (p->day != 0) {
        p->today = 0;  // otro día: el contador vuelve a 0
    }
    p->day = day;
    return true;
}

uint32_t pom_remaining(const pom_t *p, uint32_t now)
{
    if (p->phase == POM_IDLE) return 0;
    if (p->paused) return p->left;
    int32_t r = (int32_t)(p->end - now);
    return r > 0 ? (uint32_t)r : 0;
}

float pom_fraction_left(const pom_t *p, uint32_t now)
{
    uint32_t d = p->dur[p->phase];
    if (p->phase == POM_IDLE || d == 0) return 0;
    float f = (float)pom_remaining(p, now) / (float)d;
    return f > 1 ? 1 : f;
}

bool pom_running(const pom_t *p)
{
    return p->phase != POM_IDLE && !p->paused;
}

bool pom_focus(const pom_t *p)
{
    return p->phase == POM_WORK && !p->paused;
}

const char *pom_phase_name(pom_phase_t ph)
{
    static const char *const N[POM_PHASE_COUNT] = {"idle", "work", "short_break", "long_break"};
    return (unsigned)ph < POM_PHASE_COUNT ? N[ph] : "?";
}

const char *pom_event_name(pom_event_t ev)
{
    static const char *const N[] = {"none", "started", "work done", "cycle done", "break done",
                                    "skipped", "stopped", "abandoned"};
    return (unsigned)ev < sizeof(N) / sizeof(N[0]) ? N[ev] : "?";
}
