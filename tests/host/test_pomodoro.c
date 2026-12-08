// SPEC-007 (AC-POM-01): máquina de estados del pomodoro
#include "check.h"
#include "pomodoro_logic.h"

#define S 1000u
#define MIN (60u * S)

void test_pomodoro(void)
{
    printf("pomodoro\n");
    pom_cfg_t c;
    pom_cfg_defaults(&c);
    CHECK(c.work_min == 25 && c.short_min == 5 && c.long_min == 15 && c.cycle == 4 && c.sound);

    pom_t p;
    pom_init(&p, &c);
    uint32_t t = 1000;
    CHECK(p.phase == POM_IDLE && p.index == 1 && !pom_running(&p) && !pom_focus(&p));
    CHECK(pom_tick(&p, t) == POM_EV_NONE);
    CHECK(pom_remaining(&p, t) == 0 && pom_fraction_left(&p, t) == 0);

    // Ciclo completo: 4 × (trabajo → descanso), el último largo; el descanso empieza solo y el trabajo espera
    for (int i = 1; i <= 4; i++) {
        CHECK(p.index == i);
        CHECK(pom_toggle(&p, t) == POM_EV_STARTED);
        CHECK(p.phase == POM_WORK && pom_focus(&p));
        CHECK(pom_remaining(&p, t) == 25 * MIN);
        CHECK(pom_fraction_left(&p, t + 25 * MIN / 2) > 0.49f && pom_fraction_left(&p, t + 25 * MIN / 2) < 0.51f);
        CHECK(pom_tick(&p, t + 25 * MIN - 1) == POM_EV_NONE);
        t += 25 * MIN;
        pom_event_t ev = pom_tick(&p, t);
        CHECK(ev == (i < 4 ? POM_EV_WORK_DONE : POM_EV_CYCLE_DONE));
        CHECK(p.today == i);
        CHECK(p.phase == (i < 4 ? POM_SHORT_BREAK : POM_LONG_BREAK) && pom_running(&p) && !pom_focus(&p));
        uint32_t brk = i < 4 ? 5 * MIN : 15 * MIN;
        CHECK(pom_remaining(&p, t) == brk);
        t += brk;
        CHECK(pom_tick(&p, t) == POM_EV_BREAK_DONE);
        CHECK(p.phase == POM_IDLE);
        CHECK(pom_tick(&p, t + 60 * MIN) == POM_EV_NONE);  // sigue esperando el toque
    }
    CHECK(p.index == 1 && p.today == 4);

    // Un tick tardío no alarga el descanso: empieza donde acabó el trabajo
    pom_start(&p, t);
    CHECK(pom_tick(&p, t + 25 * MIN + 2 * S) == POM_EV_WORK_DONE);
    CHECK(pom_remaining(&p, t + 25 * MIN + 2 * S) == 5 * MIN - 2 * S);
    pom_stop(&p);

    // Pausa y reanudación: el tiempo restante se conserva
    pom_init(&p, &c);
    t = 5000;
    pom_toggle(&p, t);
    t += 10 * MIN;
    pom_toggle(&p, t);  // pausa
    CHECK(p.paused && !pom_running(&p) && !pom_focus(&p));
    CHECK(pom_remaining(&p, t + 5 * MIN) == 15 * MIN);
    CHECK(pom_tick(&p, t + 9 * MIN) == POM_EV_NONE);
    t += 9 * MIN;
    pom_toggle(&p, t);  // reanuda
    CHECK(!p.paused && pom_remaining(&p, t) == 15 * MIN);
    CHECK(pom_tick(&p, t + 15 * MIN) == POM_EV_WORK_DONE && p.today == 1);

    // Pausa de trabajo de más de 10 min: anulado, no cuenta (REQ-POM-04)
    pom_init(&p, &c);
    t = 0;
    pom_start(&p, t);
    pom_pause(&p, t + MIN);
    CHECK(pom_tick(&p, t + MIN + 10 * MIN - 1) == POM_EV_NONE);
    CHECK(pom_tick(&p, t + MIN + 10 * MIN) == POM_EV_ABANDONED);
    CHECK(p.phase == POM_IDLE && p.today == 0 && p.index == 1);
    // En un descanso la pausa larga no anula nada
    pom_start(&p, t);
    pom_tick(&p, t + 25 * MIN);
    pom_pause(&p, t + 26 * MIN);
    CHECK(pom_tick(&p, t + 60 * MIN) == POM_EV_NONE && p.phase == POM_SHORT_BREAK);

    // Parar y saltar (REQ-POM-05)
    pom_init(&p, &c);
    pom_start(&p, 0);
    CHECK(pom_stop(&p) == POM_EV_STOPPED && p.phase == POM_IDLE && p.today == 0 && p.index == 1);
    CHECK(pom_stop(&p) == POM_EV_NONE);
    pom_start(&p, 0);
    CHECK(pom_skip(&p, MIN) == POM_EV_SKIPPED && p.phase == POM_SHORT_BREAK && p.today == 0);
    CHECK(pom_remaining(&p, MIN) == 5 * MIN);
    CHECK(pom_skip(&p, 2 * MIN) == POM_EV_SKIPPED && p.phase == POM_IDLE && p.index == 2);
    CHECK(pom_skip(&p, 2 * MIN) == POM_EV_NONE);

    // Desbordamiento del contador de ms
    pom_init(&p, &c);
    t = 0xFFFFFFFFu - 10 * MIN;
    pom_start(&p, t);
    CHECK(pom_tick(&p, t + 20 * MIN) == POM_EV_NONE);
    CHECK(pom_remaining(&p, t + 20 * MIN) == 5 * MIN);
    CHECK(pom_tick(&p, t + 25 * MIN) == POM_EV_WORK_DONE);

    // Duraciones de prueba y ciclo de 2
    pom_init(&p, &c);
    pom_set_durations(&p, 20 * S, 10 * S, 15 * S, 2);
    pom_start(&p, 0);
    CHECK(pom_tick(&p, 20 * S) == POM_EV_WORK_DONE);
    pom_tick(&p, 30 * S);
    pom_start(&p, 30 * S);
    CHECK(pom_tick(&p, 50 * S) == POM_EV_CYCLE_DONE && p.phase == POM_LONG_BREAK);
    CHECK(pom_tick(&p, 65 * S) == POM_EV_BREAK_DONE && p.index == 1);

    // Contador del día (REQ-POM-18)
    pom_init(&p, &c);
    p.today = 3;
    CHECK(!pom_day(&p, 0));            // sin hora válida no cambia
    CHECK(pom_day(&p, 20261207) && p.today == 3);  // fecha desconocida antes: se conserva
    CHECK(!pom_day(&p, 20261207) && p.today == 3);
    CHECK(pom_day(&p, 20261208) && p.today == 0 && p.day == 20261208);

    // Ajustes (REQ-POM-17)
    pom_cfg_t k;
    pom_cfg_defaults(&k);
    CHECK(pom_cfg_set(&k, "work_min", "50") && k.work_min == 50);
    CHECK(!pom_cfg_set(&k, "work_min", "4") && !pom_cfg_set(&k, "work_min", "91") && !pom_cfg_set(&k, "work_min", "x"));
    CHECK(pom_cfg_set(&k, "short_min", "10") && pom_cfg_set(&k, "long_min", "30") && pom_cfg_set(&k, "cycle", "2"));
    CHECK(!pom_cfg_set(&k, "cycle", "9") && !pom_cfg_set(&k, "nope", "1"));
    CHECK(pom_cfg_set(&k, "sound", "off") && !k.sound && !pom_cfg_set(&k, "sound", "maybe"));
    k.work_min = 0;
    k.cycle = 20;
    CHECK(pom_cfg_sanitize(&k) == 2 && k.work_min == 25 && k.cycle == 4 && k.short_min == 10);
    pom_init(&p, &k);
    CHECK(p.dur[POM_WORK] == 25 * MIN && p.dur[POM_SHORT_BREAK] == 10 * MIN && p.dur[POM_LONG_BREAK] == 30 * MIN);
    CHECK(pom_phase_name(POM_LONG_BREAK)[0] == 'l' && pom_event_name(POM_EV_ABANDONED)[0] == 'a');
}
