// REQ-CAR-02, REQ-CAR-03
#include "check.h"
#include "face_geom.h"

void test_face(void)
{
    printf("face\n");
    for (int i = 0; i < FACE_COUNT; i++) {
        CHECK(face_expr_from_name(face_expr_name((face_expr_t)i)) == i);
        int ms = face_transition_ms((face_expr_t)i);
        CHECK(ms >= 75 && ms <= 300);
        const face_geom_t *g = face_geom((face_expr_t)i);
        CHECK(g->eye.w > 0 && g->eye.h > 0);
        CHECK(g->eye.radius <= g->eye.w / 2 && g->eye.radius <= g->eye.h / 2);
        // los dos ojos caben en la pantalla redonda (con margen)
        float half = g->sep / 2 + g->eye.w / 2;
        CHECK(half < FACE_SIZE / 2 - 40);
    }
    CHECK(face_expr_from_name("nope") == -1 && face_expr_from_name(NULL) == -1);

    // Interpolación: extremos exactos y punto medio
    const face_geom_t *a = face_geom(FACE_NEUTRAL), *b = face_geom(FACE_SURPRISED);
    face_geom_t m;
    face_geom_lerp(a, b, 0, &m);
    CHECK(m.eye.w == a->eye.w && m.sep == a->sep);
    face_geom_lerp(a, b, 1, &m);
    CHECK(m.eye.w == b->eye.w && m.eye.glint == b->eye.glint);
    face_geom_lerp(a, b, 0.5f, &m);
    CHECK(m.eye.w == (a->eye.w + b->eye.w) / 2 && m.cy == (a->cy + b->cy) / 2);
    face_geom_lerp(a, face_geom(FACE_DIZZY), 0.5f, &m);
    CHECK(m.eye.spiral == 0.5f);  // la espiral entra con fundido

    // Reflejo del ojo derecho
    face_eye_t r;
    face_eye_mirror(&face_geom(FACE_SAD)->eye, &r);
    CHECK(r.lid_angle == -face_geom(FACE_SAD)->eye.lid_angle && r.dx == -face_geom(FACE_SAD)->eye.dx);
}
