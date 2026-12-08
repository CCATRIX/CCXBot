// SPEC-005 (AC-PRE-01): nivel, fondo, medidor, «movida», franja nocturna, notificaciones, estado y ajustes
#include <math.h>
#include <stdlib.h>
#include "check.h"
#include "presence_logic.h"
#include "shake.h"

#define NEAR(a, b, tol) CHECK(fabsf((float)(a) - (float)(b)) <= (tol))

static void sine(int16_t *buf, int n, float amp)
{
    for (int i = 0; i < n; i++) buf[i] = (int16_t)(amp * 32767 * sinf(2 * 3.14159265f * 440 * i / 16000.0f));
}

// Ventanas de 100 ms a un nivel dado; devuelve las detecciones de sonido sostenido
static int feed(pres_floor_t *f, pres_meter_t *m, const float *levels, int n, int margin, int wake)
{
    int det = 0;
    for (int i = 0; i < n; i++) {
        pres_floor_add(f, levels[i]);
        det += pres_meter_step(m, pres_is_loud(levels[i], pres_floor_get(f), (float)margin), wake);
    }
    return det;
}

static void test_level(void)
{
    static int16_t b[1600];
    for (int i = 0; i < 1600; i++) b[i] = 0;
    NEAR(pres_level_dbfs(b, 1600), PRES_DB_MIN, 0.01f);
    sine(b, 1600, 1.0f);
    NEAR(pres_level_dbfs(b, 1600), -3.01f, 0.1f);  // seno a fondo de escala: −3 dBFS
    sine(b, 1600, 0.01f);
    NEAR(pres_level_dbfs(b, 1600), -43.0f, 0.2f);
    NEAR(pres_level_dbfs(b, 0), PRES_DB_MIN, 0.01f);
}

static void test_floor(void)
{
    pres_floor_t f;
    pres_floor_init(&f, -55);
    NEAR(pres_floor_get(&f), -55, 0.01f);  // sin datos: el inicial
    CHECK(!pres_floor_ready(&f));
    for (int i = 0; i < 49; i++) pres_floor_add(&f, -70);   // 4,9 s: aún el inicial
    NEAR(pres_floor_get(&f), -55, 0.01f);
    CHECK(!pres_floor_ready(&f));
    for (int i = 0; i < 1; i++) pres_floor_add(&f, -70);    // 5 s
    CHECK(pres_floor_ready(&f));
    NEAR(pres_floor_get(&f), -70, 0.5f);
    // Con conversación el 50 % del tiempo, el percentil 20 sigue en el silencio
    for (int i = 0; i < 3000; i++) pres_floor_add(&f, (i / 10) % 2 ? -30 : -68);
    NEAR(pres_floor_get(&f), -68, 0.5f);
    // Ventana de 5 min: si la sala se vuelve más ruidosa de forma estable, el fondo la sigue
    for (int i = 0; i < 3100; i++) pres_floor_add(&f, -50);
    NEAR(pres_floor_get(&f), -50, 0.5f);
    // Valores fuera de rango
    pres_floor_t g;
    pres_floor_init(&g, -500);
    NEAR(pres_floor_get(&g), PRES_DB_MIN, 0.01f);
}

static void test_meter(void)
{
    // Fondo establecido a −65 dB
    pres_floor_t f;
    pres_meter_t m = {0};
    pres_floor_init(&f, -65);
    float quiet[600];
    for (int i = 0; i < 600; i++) quiet[i] = -65 + (i % 3) * 0.5f;
    CHECK(feed(&f, &m, quiet, 600, 10, 1500) == 0);

    // Palmada o portazo: 0,3 s fuertes y silencio → no despierta
    float clap[40];
    for (int i = 0; i < 40; i++) clap[i] = i < 3 ? -20 : -65;
    CHECK(feed(&f, &m, clap, 40, 10, 1500) == 0);
    // Varias palmadas separadas por 2 s → tampoco (el silencio vacía el medidor)
    int d = 0;
    for (int k = 0; k < 5; k++) d += feed(&f, &m, clap, 20, 10, 1500);
    CHECK(d == 0);

    // Conversación con pausas: 0,6 s de voz y 0,3 s de pausa → despierta
    float talk[90];
    for (int i = 0; i < 90; i++) talk[i] = (i % 9) < 6 ? -40 : -64;
    CHECK(feed(&f, &m, talk, 90, 10, 1500) >= 1);

    // 1,5 s seguidos justo por encima del umbral → despierta; justo por debajo → no
    pres_meter_t m2 = {0};
    float above[15], below[30];
    for (int i = 0; i < 15; i++) above[i] = -54.5f;
    for (int i = 0; i < 30; i++) below[i] = -55.6f;
    CHECK(feed(&f, &m2, below, 30, 10, 1500) == 0);
    m2.ms = 0;
    CHECK(feed(&f, &m2, above, 15, 10, 1500) == 1);
    CHECK(m2.ms == 0);  // tras detectar se vacía

    // Mínimo absoluto: con un fondo de −90 dB, −75 dB no es «fuerte» aunque supere el margen
    CHECK(!pres_is_loud(-75, -90, 10));
    CHECK(pres_is_loud(-60, -90, 10));
}

static void test_move(void)
{
    shake_t s;
    shake_init(&s);
    uint32_t t = 0;
    int moved = 0, starts = 0;
    for (int i = 0; i < SHAKE_WARMUP + 100; i++, t += 20) {
        shake_step(&s, t, 0.002f * (i % 3), 0, 1.0f);  // quieta: 0,001–0,005 g
        moved += s.moved;
    }
    CHECK(moved == 0);
    // Golpe suave en la mesa (~0,07 g) → no
    shake_step(&s, t += 20, 0, 0, 1.07f);
    moved += s.moved;
    for (int i = 0; i < 100; i++, t += 20) { shake_step(&s, t, 0, 0, 1.0f); moved += s.moved; }
    CHECK(moved == 0);
    // Cogerla (0,14 g durante unas muestras) → sí, una sola vez por segundo
    for (int i = 0; i < 10; i++, t += 20) {
        starts += shake_step(&s, t, 0.14f, 0, 1.0f) == SHAKE_START;
        moved += s.moved;
    }
    CHECK(moved == 1);
    CHECK(starts == 0);  // no es un agitado
    // Umbral configurable (REQ-PRE-10)
    for (int i = 0; i < 100; i++, t += 20) shake_step(&s, t, 0, 0, 1.0f);
    s.move_g = 0.3f;
    moved = 0;
    for (int i = 0; i < 10; i++, t += 20) { shake_step(&s, t, 0.2f, 0, 1.0f); moved += s.moved; }
    CHECK(moved == 0);
}

static void test_night(void)
{
    CHECK(pres_in_night(0, 420, 0));
    CHECK(pres_in_night(0, 420, 419));
    CHECK(!pres_in_night(0, 420, 420));
    CHECK(!pres_in_night(0, 420, 23 * 60 + 59));
    // Cruza la medianoche: 23:00–07:00
    CHECK(pres_in_night(1380, 420, 1380));
    CHECK(pres_in_night(1380, 420, 30));
    CHECK(!pres_in_night(1380, 420, 720));
    CHECK(!pres_in_night(600, 600, 600));  // from == to: sin franja
    CHECK(pres_parse_hhmm("07:00") == 420);
    CHECK(pres_parse_hhmm("0:05") == 5);
    CHECK(pres_parse_hhmm("23:59") == 1439);
    CHECK(pres_parse_hhmm("24:00") == -1);
    CHECK(pres_parse_hhmm("7:5") == -1);
    CHECK(pres_parse_hhmm("ab") == -1);
    CHECK(pres_parse_hhmm(NULL) == -1);
    // Notificaciones (REQ-PRE-07, REQ-PRE-08)
    CHECK(pres_notify_shows(0, false) && pres_notify_sounds(0, false));
    CHECK(!pres_notify_shows(0, true) && !pres_notify_sounds(0, true));
    CHECK(pres_notify_shows(1, true) && !pres_notify_sounds(1, true));
    CHECK(pres_notify_shows(2, true) && pres_notify_sounds(2, true));
}

static void test_sm(void)
{
    const uint32_t MIN = 60 * 1000;
    pres_sm_cfg_t c = {.enabled = true, .day_off_ms = 25 * MIN, .night_off_ms = 2 * MIN};
    pres_sm_t s;
    uint32_t t = 1000;
    pres_sm_init(&s, &c, t);
    // De día: encendida hasta 25 min de reposo
    CHECK(pres_sm_tick(&s, t + 25 * MIN - 1, false) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&s, t + 25 * MIN, false) == PRES_TURN_OFF);
    CHECK(s.off && s.cause == PRES_CAUSE_IDLE);
    CHECK(pres_sm_tick(&s, t + 30 * MIN, false) == PRES_NO_CHANGE);
    // Sonido sostenido: enciende y reinicia el reposo
    t += 30 * MIN;
    CHECK(pres_sm_presence(&s, PRES_CAUSE_SOUND, t) == PRES_TURN_ON);
    CHECK(!s.off && s.cause == PRES_CAUSE_SOUND && s.wakes == 1 && s.offs == 1);
    CHECK(pres_sm_presence(&s, PRES_CAUSE_MOTION, t + 10) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&s, t + 10 + 25 * MIN - 1, false) == PRES_NO_CHANGE);
    // REQ-PRE-04b (AC-PRE-10): encendida, el sonido (la tele) no reinicia el reposo y se apaga a su hora
    CHECK(pres_sm_presence(&s, PRES_CAUSE_SOUND, t + 20 * MIN) == PRES_NO_CHANGE);
    CHECK(s.last_presence == t + 10 && s.cause == PRES_CAUSE_SOUND);
    CHECK(pres_sm_tick(&s, t + 10 + 25 * MIN, false) == PRES_TURN_OFF);
    // Apagada, el sonido la enciende
    CHECK(pres_sm_presence(&s, PRES_CAUSE_SOUND, t + 10 + 26 * MIN) == PRES_TURN_ON);
    CHECK(s.last_presence == t + 10 + 26 * MIN);
    t += 26 * MIN + 10;
    // Presencia a mitad del reposo lo reinicia
    t += 20 * MIN;
    pres_sm_presence(&s, PRES_CAUSE_TOUCH, t);
    CHECK(pres_sm_tick(&s, t + 24 * MIN, false) == PRES_NO_CHANGE);

    // Entra la noche con reposo > 2 min: se apaga en el primer tick
    t += 3 * MIN;
    CHECK(pres_sm_tick(&s, t, true) == PRES_TURN_OFF);
    CHECK(s.cause == PRES_CAUSE_NIGHT);
    // REQ-PRE-04c (AC-PRE-11): de noche, el sonido no la despierta ni toca el reposo
    CHECK(pres_sm_presence(&s, PRES_CAUSE_SOUND, t) == PRES_NO_CHANGE);
    CHECK(s.off && s.cause == PRES_CAUSE_NIGHT && s.last_presence != t);
    // De noche, despierta con el movimiento y se vuelve a apagar a los 2 min
    CHECK(pres_sm_presence(&s, PRES_CAUSE_MOTION, t) == PRES_TURN_ON);
    CHECK(pres_sm_tick(&s, t + 2 * MIN - 1, true) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&s, t + 2 * MIN, true) == PRES_TURN_OFF);
    // Fin de la noche: se enciende sola y el reposo empieza de cero
    t += 60 * MIN;
    CHECK(pres_sm_tick(&s, t, false) == PRES_TURN_ON);
    CHECK(s.cause == PRES_CAUSE_NIGHT_END);
    CHECK(pres_sm_tick(&s, t + 25 * MIN - 1, false) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&s, t + 25 * MIN, false) == PRES_TURN_OFF);
    // Fin de la noche con la pantalla ya encendida: solo reinicia el reposo
    pres_sm_presence(&s, PRES_CAUSE_TOUCH, t += 30 * MIN);
    pres_sm_tick(&s, t + 1000, true);
    CHECK(pres_sm_tick(&s, t + 2000, false) == PRES_NO_CHANGE);
    CHECK(s.last_presence == t + 2000);

    // Entra la noche con presencia reciente: espera a 2 min sin presencia
    pres_sm_presence(&s, PRES_CAUSE_TOUCH, t += MIN);
    CHECK(pres_sm_tick(&s, t + MIN, true) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&s, t + 2 * MIN, true) == PRES_TURN_OFF);

    // Desactivado: se enciende y no se vuelve a apagar
    s.cfg.enabled = false;
    CHECK(pres_sm_tick(&s, t + 3 * MIN, true) == PRES_TURN_ON);
    CHECK(pres_sm_tick(&s, t + 300 * MIN, true) == PRES_NO_CHANGE);
    s.cfg.enabled = true;

    // Consola
    CHECK(pres_sm_force(&s, false, t) == PRES_TURN_OFF);
    CHECK(s.cause == PRES_CAUSE_CONSOLE);
    CHECK(pres_sm_force(&s, false, t) == PRES_NO_CHANGE);
    CHECK(pres_sm_force(&s, true, t) == PRES_TURN_ON);

    // Presencia apuntada 1 ms después del `now` del ciclo (placa, 2026-12-07): no debe apagar
    pres_sm_t r;
    pres_sm_init(&r, &c, 5000);
    CHECK(pres_sm_presence(&r, PRES_CAUSE_TOUCH, 5001) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&r, 5000, false) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&r, 5000, true) == PRES_NO_CHANGE);
    CHECK(!r.off);

    // Desbordamiento del contador de ms (49 días)
    pres_sm_t w;
    pres_sm_init(&w, &c, 0xFFFFFF00u);
    CHECK(pres_sm_tick(&w, 0x00000100u, false) == PRES_NO_CHANGE);
    CHECK(pres_sm_tick(&w, 0xFFFFFF00u + 25 * MIN, false) == PRES_TURN_OFF);
    CHECK_STR(pres_cause_name(PRES_CAUSE_NIGHT_END), "night end");
    CHECK_STR(pres_cause_name(PRES_CAUSE_COUNT), "?");
}

static void test_cfg(void)
{
    pres_cfg_t c;
    pres_cfg_defaults(&c);
    CHECK(c.enabled && c.night && c.off_min == 10 && c.night_from == 0 && c.night_to == 420);
    CHECK(c.margin_db == 10 && c.wake_ms == 1500 && c.motion_mg == 100);
    CHECK(pres_cfg_set(&c, "off_min", "5") && c.off_min == 5);
    CHECK(!pres_cfg_set(&c, "off_min", "0") && c.off_min == 5);
    CHECK(!pres_cfg_set(&c, "off_min", "121"));
    CHECK(!pres_cfg_set(&c, "off_min", "5x"));
    CHECK(pres_cfg_set(&c, "night_from", "23:30") && c.night_from == 1410);
    CHECK(pres_cfg_set(&c, "night_to", "06:45") && c.night_to == 405);
    CHECK(!pres_cfg_set(&c, "night_to", "6"));
    CHECK(pres_cfg_set(&c, "night", "off") && !c.night);
    CHECK(pres_cfg_set(&c, "enabled", "no") && !c.enabled);
    CHECK(!pres_cfg_set(&c, "enabled", "maybe"));
    CHECK(pres_cfg_set(&c, "margin_db", "4") && !pres_cfg_set(&c, "margin_db", "31"));
    CHECK(pres_cfg_set(&c, "wake_ms", "5000") && !pres_cfg_set(&c, "wake_ms", "499"));
    CHECK(pres_cfg_set(&c, "motion_mg", "30") && !pres_cfg_set(&c, "motion_mg", "501"));
    CHECK(!pres_cfg_set(&c, "volume", "3"));
    CHECK(!pres_cfg_set(&c, NULL, "3"));
    // Valores corruptos de NVS → por defecto (como REQ-SIS-06)
    c.off_min = 0;
    c.night_to = 5000;
    c.margin_db = 99;
    c.wake_ms = 1;
    c.motion_mg = 3;
    CHECK(pres_cfg_sanitize(&c) == 5);
    CHECK(c.off_min == 10 && c.night_to == 420 && c.margin_db == 10 && c.wake_ms == 1500 && c.motion_mg == 100);
    CHECK(pres_cfg_sanitize(&c) == 0);
}

void test_presence(void)
{
    printf("presence\n");
    test_level();
    test_floor();
    test_meter();
    test_move();
    test_night();
    test_sm();
    test_cfg();

    // SPEC-008 (AC-NAV-01): volver a la cara
    CHECK(!pres_nav_return(59999, 60, false, false));
    CHECK(pres_nav_return(60000, 60, false, false));
    CHECK(!pres_nav_return(600000, 60, true, false));   // ya en la cara
    CHECK(!pres_nav_return(600000, 60, false, true));   // red o pomodoro en curso
    CHECK(!pres_nav_return(600000, 0, false, false));   // desactivado
    pres_cfg_t h;
    pres_cfg_defaults(&h);
    CHECK(h.home_s == 60);
    CHECK(pres_cfg_set(&h, "home_s", "0") && h.home_s == 0);
    CHECK(pres_cfg_set(&h, "home_s", "15") && pres_cfg_set(&h, "home_s", "600") && h.home_s == 600);
    CHECK(!pres_cfg_set(&h, "home_s", "14") && !pres_cfg_set(&h, "home_s", "601") && !pres_cfg_set(&h, "home_s", "-1"));
    h.home_s = 5;
    CHECK(pres_cfg_sanitize(&h) == 1 && h.home_s == 60);
    h.home_s = 0;
    CHECK(pres_cfg_sanitize(&h) == 0 && h.home_s == 0);
}
