// CCXBot · energía: lectura periódica de la PMU y avisos de batería (REQ-SIS-26, REQ-SIS-37)
#pragma once

#include <stdbool.h>
#include "driver/i2c_master.h"
#include "pmu.h"

// Arranca la lectura cada 5 s. Si la PMU no responde, power_get devuelve false.
void power_start(i2c_master_bus_handle_t bus);
bool power_get(pmu_status_t *out);
