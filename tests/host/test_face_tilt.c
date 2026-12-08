// SPEC-004, enmienda 3 (AC-CAR-13): los ojos se deslizan al inclinar la placa
#include <math.h>
#include "check.h"
#include "face_anim.h"
#include "face_geom.h"
#include "face_tilt.h"

#define DEG (3.14159265f / 180)
static const face_tilt_map_t MAP = {0, 1, 1, 1};

// Placa de pie (gravedad en +y) inclinada `deg` grados en x de pantalla y `deg_y` hacia delante
static void grav(float deg_x, float deg_y, float a[3])
{
    a[0] = sinf(deg_x * DEG);
    a[1] = cosf(deg_x * DEG) * cosf(deg_y * DEG);
    a[2] = cosf(deg_x * DEG) * sinf(deg_y * DEG);
}

static void run(face_tilt_t *t, float deg_x, float deg_y, float secs, bool en, float *ox, float *oy, float *peak)
{
    float a[3];
    grav(deg_x, deg_y, a);
    for (int i = 0; i < (int)(secs / 0.025f); i++) {
        face_tilt_step(t, 0.025f, a, &MAP, en, ox, oy);
        if (peak && fabsf(*ox) > *peak) *peak = fabsf(*ox);
    }
}

void test_face_tilt(void)
{
    printf("face_tilt\n");
    face_tilt_t t;
    float ox, oy, peak;

    // En reposo y dentro de la zona muerta: nada
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    CHECK(fabsf(ox) < 0.01f && fabsf(oy) < 0.01f);
    run(&t, 1.2f, 0, 1, true, &ox, &oy, NULL);
    CHECK(fabsf(ox) < 0.01f);
    CHECK(t.drift > 0.95f);

    // Inclinada 6°: ~ (6 - 1,5) · 6 = 27 px hacia el lado que baja, sin pasarse más de un 10 %
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    peak = 0;
    run(&t, 6, 0, 0.5f, true, &ox, &oy, &peak);
    CHECK(fabsf(ox - 27) < 2);
    CHECK(peak < 27 * 1.1f);
    CHECK(fabsf(oy) < 2);  // de pie, la gravedad también se acorta un poco en y: el ojo va en arco hacia el nuevo «abajo»
    CHECK(t.drift < 0.2f);  // mirada aleatoria atenuada
    // Hacia el otro lado y en el eje vertical (inclinarla hacia delante aleja la gravedad de y: los ojos suben)
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    run(&t, -6, 0, 0.5f, true, &ox, &oy, NULL);
    CHECK(fabsf(ox + 27) < 2);
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    run(&t, 0, 20, 0.5f, true, &ox, &oy, NULL);
    CHECK(oy < -5 && fabsf(ox) < 1);

    // Llega en ~0,3 s
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    run(&t, 6, 0, 0.3f, true, &ox, &oy, NULL);
    CHECK(ox > 27 * 0.8f);

    // Máximo de 60 px
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    run(&t, 40, 0, 1, true, &ox, &oy, NULL);
    CHECK(fabsf(hypotf(ox, oy) - FACE_TILT_MAX_PX) < 1);
    CHECK(ox > 50);

    // Apoyada inclinada: se queda 3 s y luego vuelve al centro con suavidad
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    run(&t, 10, 0, 2.5f, true, &ox, &oy, NULL);
    CHECK(ox > 40);
    run(&t, 10, 0, 3.5f, true, &ox, &oy, NULL);
    CHECK(fabsf(ox) < 3);
    CHECK(t.drift > 0.5f);
    // y al volver a plano desde ahí, se deslizan al lado contrario (la nueva posición de reposo es la inclinada)
    run(&t, 0, 0, 0.5f, true, &ox, &oy, NULL);
    CHECK(ox < -30);

    // Desactivado (mareo): vuelven al centro
    face_tilt_init(&t);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    run(&t, 8, 0, 0.5f, true, &ox, &oy, NULL);
    CHECK(ox > 30);
    run(&t, 8, 0, 0.6f, false, &ox, &oy, NULL);
    CHECK(fabsf(ox) < 2);

    // Lecturas inválidas (0 g o golpe de 5 g) no mueven nada ni rompen el estado
    face_tilt_init(&t);
    float z[3] = {0, 0, 0}, big[3] = {5, 0, 0};
    face_tilt_step(&t, 0.025f, z, &MAP, true, &ox, &oy);
    CHECK(!t.init && ox == 0 && oy == 0);
    run(&t, 0, 0, 1, true, &ox, &oy, NULL);
    face_tilt_step(&t, 0.025f, big, &MAP, true, &ox, &oy);
    CHECK(fabsf(ox) < 0.5f);
    CHECK(!isnan(ox) && !isnan(oy));

    // Ejes y signos del mapa
    face_tilt_map_t inv = {1, 0, -1, 1};
    face_tilt_init(&t);
    float a[3] = {0, 1, 0};
    for (int i = 0; i < 40; i++) face_tilt_step(&t, 0.025f, a, &inv, true, &ox, &oy);
    grav(8, 0, a);  // cambia la componente 0 (que aquí es la y de pantalla)
    for (int i = 0; i < 20; i++) face_tilt_step(&t, 0.025f, a, &inv, true, &ox, &oy);
    CHECK(oy > 30 && fabsf(ox) < 5);

    // Con el desplazamiento máximo, ningún ojo de ninguna expresión se sale del círculo (lo acota face_eye_compose)
    int out = 0;
    for (int e = 0; e < FACE_COUNT; e++) {
        const face_geom_t *g = face_geom((face_expr_t)e);
        face_eye_t right;
        face_eye_mirror(&g->eye, &right);
        for (int k = 0; k < 8; k++) {
            float ang = k * 3.14159265f / 4;
            face_eye_pose_t p = {FACE_TILT_MAX_PX * cosf(ang), FACE_TILT_MAX_PX * sinf(ang), 1, 1, 0, 0, 0};
            face_drawn_eye_t d;
            face_eye_compose(g, -1, &g->eye, &p, 0, 0, &d);
            out += face_eye_overflow(&d, FACE_SIZE / 2.0f - FACE_EDGE_MARGIN) > 0.5f;
            face_eye_compose(g, 1, &right, &p, 0, 0, &d);
            out += face_eye_overflow(&d, FACE_SIZE / 2.0f - FACE_EDGE_MARGIN) > 0.5f;
        }
    }
    CHECK(out == 0);
}
