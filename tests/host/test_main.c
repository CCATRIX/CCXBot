// CCXBot · tests en host de la lógica pura (AC-SIS-13, AC-SIS-19)
#include "check.h"

int g_checks, g_failures;

void test_settings(void);
void test_net(void);
void test_notify(void);
void test_power(void);
void test_face(void);
void test_face_brain(void);
void test_shake(void);
void test_face_anim(void);
void test_weather(void);
void test_presence(void);
void test_face_tilt(void);
void test_pomodoro(void);

int main(void)
{
    test_settings();
    test_net();
    test_notify();
    test_power();
    test_face();
    test_face_brain();
    test_shake();
    test_face_anim();
    test_weather();
    test_presence();
    test_face_tilt();
    test_pomodoro();
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
