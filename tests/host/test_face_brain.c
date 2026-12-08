// REQ-CAR-07..11, REQ-CAR-15, REQ-CAR-16 (AC-CAR-09)
#include "check.h"
#include "face_brain.h"

// Expresión dominante en una ventana, ignorando los parpadeos
static face_expr_t settle(face_brain_t *b, uint32_t *now, uint32_t ms, bool urgent)
{
    face_out_t o;
    face_expr_t last = FACE_COUNT;
    for (uint32_t t = 0; t < ms; t += 10) {
        face_brain_tick(b, *now, urgent, &o);
        if (o.expr != FACE_BLINK) {
            last = o.expr;
        }
        *now += 10;
    }
    return last;
}

void test_face_brain(void)
{
    printf("face_brain\n");
    face_brain_t b;
    face_out_t o;
    uint32_t now = 1000;
    face_brain_init(&b, now, 42);
    CHECK(settle(&b, &now, 500, false) == FACE_NEUTRAL);

    // Parpadea en 2-6 s y la mirada cambia
    int blinks = 0;
    float gx0 = b.gaze_x;
    bool gaze_moved = false;
    for (int i = 0; i < 2000; i++) {  // 20 s
        face_brain_tick(&b, now, false, &o);
        if (o.expr == FACE_BLINK) blinks++;
        if (b.gaze_x != gx0) gaze_moved = true;
        CHECK(o.gaze_x >= -1 && o.gaze_x <= 1);
        now += 10;
    }
    CHECK(blinks > 0 && gaze_moved);

    // Reposo: aburrido a los 5 min, dormido a los 15 con atenuado
    face_brain_init(&b, now, 7);
    now += 5 * 60 * 1000 - 1000;
    CHECK(settle(&b, &now, 500, false) == FACE_NEUTRAL);
    now += 1000;
    CHECK(settle(&b, &now, 500, false) == FACE_BORED);
    now += 10 * 60 * 1000;
    face_brain_tick(&b, now, false, &o);
    CHECK(o.expr == FACE_SLEEPY && o.dim && o.gaze_x == 0);
    // Un toque la despierta pasando por sorprendido
    face_brain_event(&b, FACE_EV_TOUCH, now);
    CHECK(settle(&b, &now, 300, false) == FACE_SURPRISED);
    face_brain_tick(&b, now, false, &o);
    CHECK(!o.dim);
    CHECK(settle(&b, &now, 1500, false) == FACE_NEUTRAL);

    // Toque: feliz 2 s
    face_brain_event(&b, FACE_EV_TOUCH, now);
    CHECK(settle(&b, &now, 1500, false) == FACE_HAPPY);
    CHECK(settle(&b, &now, 1000, false) == FACE_NEUTRAL);

    // Agitado: mareado mientras dura y 3 s más
    face_brain_event(&b, FACE_EV_SHAKE_START, now);
    CHECK(settle(&b, &now, 2000, false) == FACE_DIZZY);
    face_brain_event(&b, FACE_EV_SHAKE_END, now);
    CHECK(settle(&b, &now, 2500, false) == FACE_DIZZY);
    CHECK(settle(&b, &now, 1000, false) == FACE_NEUTRAL);
    face_brain_tick(&b, now, false, &o);

    // Aviso: sorprendido 2 s; urgente: sorprendido y triste hasta que se lea
    face_brain_event(&b, FACE_EV_NOTIFY_WARNING, now);
    CHECK(settle(&b, &now, 1500, false) == FACE_SURPRISED);
    CHECK(settle(&b, &now, 1000, false) == FACE_NEUTRAL);
    face_brain_event(&b, FACE_EV_NOTIFY_URGENT, now);
    CHECK(settle(&b, &now, 1500, true) == FACE_SURPRISED);
    CHECK(settle(&b, &now, 3000, true) == FACE_SAD);
    CHECK(settle(&b, &now, 500, false) == FACE_NEUTRAL);  // leída

    // Info: mira hacia arriba
    face_brain_event(&b, FACE_EV_NOTIFY_INFO, now);
    face_brain_tick(&b, now + 200, false, &o);
    CHECK(o.gaze_y == -1);

    // Batería baja: triste 5 s
    now += 2000;
    face_brain_event(&b, FACE_EV_BATTERY_LOW, now);
    CHECK(settle(&b, &now, 4000, false) == FACE_SAD);
    CHECK(settle(&b, &now, 1500, false) == FACE_NEUTRAL);

    // face_set fija y temporal (REQ-CAR-11); el mareado manda
    face_brain_set(&b, FACE_HAPPY, 0, now);
    CHECK(settle(&b, &now, 10000, false) == FACE_HAPPY);
    face_brain_auto(&b, now);
    CHECK(settle(&b, &now, 500, false) == FACE_NEUTRAL);
    face_brain_set(&b, FACE_SAD, 1000, now);
    CHECK(settle(&b, &now, 800, false) == FACE_SAD);
    CHECK(settle(&b, &now, 500, false) == FACE_NEUTRAL);

    // Desplazamiento AMOLED: cambia cada 2 min dentro de ±12 px
    face_brain_init(&b, now, 99);
    int changes = 0, lx = 0, ly = 0;
    for (int i = 0; i < 10; i++) {
        now += 2 * 60 * 1000;
        face_brain_tick(&b, now, false, &o);
        CHECK(o.shift_x >= -12 && o.shift_x <= 12 && o.shift_y >= -12 && o.shift_y <= 12);
        if (o.shift_x != lx || o.shift_y != ly) changes++;
        lx = o.shift_x; ly = o.shift_y;
    }
    CHECK(changes >= 8);

    // Desbordamiento del contador de ms
    face_brain_init(&b, 0xFFFFF000u, 3);
    now = 0xFFFFF000u;
    face_brain_event(&b, FACE_EV_TOUCH, now);
    CHECK(settle(&b, &now, 1500, false) == FACE_HAPPY);
    CHECK(settle(&b, &now, 1000, false) == FACE_NEUTRAL);

    // SPEC-007 (REQ-POM-11): concentrada durante el trabajo, sin aburrirse, dormirse ni hacer gestos
    {
        face_brain_t f;
        uint32_t t = 1000;
        face_brain_init(&f, t, 7);
        face_brain_focus(&f, true, t);
        face_out_t o;
        int focused = 0, other = 0, quirks = 0;
        float maxg = 0;
        for (uint32_t k = 0; k < 40 * 60 * 1000; k += 25) {
            face_brain_tick(&f, t + k, false, &o);
            if (o.expr == FACE_FOCUSED) focused++;
            else if (o.expr != FACE_BLINK) other++;
            if (o.quirk != FACE_QUIRK_NONE) quirks++;
            if (o.gaze_x > maxg) maxg = o.gaze_x;
        }
        CHECK(focused > 0 && other == 0 && quirks == 0);
        CHECK(maxg <= 0.25f + 1e-4f);
        t += 40 * 60 * 1000;
        face_brain_focus(&f, false, t);
        face_brain_tick(&f, t + 1000, false, &o);
        CHECK(o.expr == FACE_NEUTRAL || o.expr == FACE_BLINK);
        face_brain_focus(&f, true, t);
        face_brain_set(&f, FACE_HAPPY, 3000, t);  // una reacción se ve por encima
        face_brain_tick(&f, t + 500, false, &o);
        CHECK(o.expr == FACE_HAPPY);
        CHECK(face_expr_from_name("focused") == FACE_FOCUSED);
    }
}
