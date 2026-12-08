// CCXBot · comprobaciones de arranque de la placa (SPEC-001)
#pragma once

#include "driver/i2c_master.h"

// REQ-BAS-06: log de versiones, flash, PSRAM y memoria libre.
void board_check_log_system(void);

// REQ-BAS-07: escanea el bus I2C compartido y avisa de los dispositivos esperados que no responden.
// Devuelve cuántos de los esperados faltan.
int board_check_i2c_scan(i2c_master_bus_handle_t bus);
