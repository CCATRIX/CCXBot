// CCXBot · RTC PCF85063: driver mínimo (REQ-SIS-22, REQ-SIS-23, ADR-005)
#pragma once

#include <stdbool.h>
#include <time.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

// Registra el PCF85063 en el bus I2C compartido del BSP (REQ-CON-04).
esp_err_t pcf85063_init(i2c_master_bus_handle_t bus, uint8_t addr);

// Lee la hora UTC guardada. *valid es false si el oscilador se paró (flag OS: se perdió la alimentación)
// o si la fecha no es coherente.
esp_err_t pcf85063_read_utc(struct tm *out, bool *valid);

// Guarda la hora UTC. Al escribir los segundos se borra el flag OS.
esp_err_t pcf85063_write_utc(const struct tm *utc);
