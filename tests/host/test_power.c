// REQ-SIS-37
#include <stdbool.h>
#include "check.h"
#include "power_logic.h"

void test_power(void)
{
    printf("power\n");
    battery_alert_t st = {0};
    CHECK(battery_alert_step(&st, true, false, 50) == 0);
    CHECK(battery_alert_step(&st, true, false, 14) == 1);  // aviso
    CHECK(battery_alert_step(&st, true, false, 12) == 0);  // una vez por descarga
    CHECK(battery_alert_step(&st, true, false, 4) == 2);   // urgente
    CHECK(battery_alert_step(&st, true, false, 3) == 0);
    CHECK(battery_alert_step(&st, true, true, 3) == 0);    // se conecta el USB: termina la descarga
    CHECK(battery_alert_step(&st, true, false, 10) == 1);  // nueva descarga
    CHECK(battery_alert_step(&st, false, false, 0) == 0);  // sin batería
    battery_alert_t st2 = {0};
    CHECK(battery_alert_step(&st2, true, false, 2) == 2);  // directamente crítica
    CHECK(battery_alert_step(&st2, true, false, 1) == 0);
    CHECK(battery_alert_step(&st2, true, false, -1) == 0); // lectura inválida
}
