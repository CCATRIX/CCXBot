// CCXBot · vuelca los ojos tal como se dibujan (components/face) en JSON para tools/facesheet.py (REQ-CAR-01)
#include <stdio.h>
#include "face_anim.h"
#include "face_geom.h"

static void eye(const face_drawn_eye_t *d)
{
    printf("{\"cx\":%g,\"cy\":%g,\"w\":%g,\"h\":%g,\"radius\":%g,\"lid\":%g,\"lid_angle\":%g,\"cut\":%g,"
           "\"glint\":%g,\"glint_dx\":%g,\"glint_dy\":%g,\"spiral\":%g}",
           d->cx, d->cy, d->w, d->h, d->radius, d->lid, d->lid_angle, d->cut, d->glint, d->glint_dx, d->glint_dy,
           d->spiral);
}

int main(void)
{
    // Las 8 expresiones de frente y, después, miradas y gestos (enmienda 1: cada ojo con su pose)
    static const struct {
        int expr;
        float gx, gy;
        face_quirk_t q;
        unsigned q_ms;
        const char *name;
    } V[] = {
        {FACE_NEUTRAL, -1, 0, 0, 0, "look left"},
        {FACE_NEUTRAL, 1, -0.7f, 0, 0, "look right-up"},
        {FACE_NEUTRAL, 0.3f, 1, 0, 0, "look down"},
        {FACE_NEUTRAL, 0, 0, FACE_QUIRK_WINK_L, FACE_QUIRK_WINK_MS / 2, "wink"},
        {FACE_NEUTRAL, 0.4f, 0, FACE_QUIRK_CURIOUS_R, 900, "curious"},
        {FACE_HAPPY, 0, 0, FACE_QUIRK_HOP, FACE_QUIRK_HOP_MS / 4, "happy hop"},
        {FACE_SURPRISED, 1, 0.5f, 0, 0, "surprised, right-down"},
        {FACE_SAD, -0.6f, 0.8f, 0, 0, "sad, looking down"},
    };
    int n = FACE_COUNT + (int)(sizeof(V) / sizeof(V[0]));
    printf("[");
    for (int i = 0; i < n; i++) {
        bool extra = i >= FACE_COUNT;
        const face_geom_t *g = face_geom((face_expr_t)(extra ? V[i - FACE_COUNT].expr : i));
        float gx = extra ? V[i - FACE_COUNT].gx : 0, gy = extra ? V[i - FACE_COUNT].gy : 0;
        face_eye_t right;
        face_eye_mirror(&g->eye, &right);
        printf("%s{\"name\":\"%s\"", i ? "," : "", extra ? V[i - FACE_COUNT].name : face_expr_name((face_expr_t)i));
        for (int s = 0; s < 2; s++) {
            int side = s ? 1 : -1;
            face_eye_pose_t p;
            face_pose_eye(side, gx, gy, 0, 0, &p);
            if (extra && V[i - FACE_COUNT].q) {
                face_quirk_apply(V[i - FACE_COUNT].q, V[i - FACE_COUNT].q_ms, side, &p);
            }
            face_drawn_eye_t d;
            face_eye_compose(g, side, s ? &right : &g->eye, &p, 0, 0, &d);
            printf(",\"%s\":", s ? "right" : "left");
            eye(&d);
        }
        printf("}");
    }
    printf("]\n");
    return 0;
}
