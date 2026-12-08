// CCXBot · hora: zona horaria, SNTP y RTC (REQ-SIS-21..25)
#pragma once

#include <stdbool.h>
#include <time.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

typedef enum {
    CLOCK_SOURCE_NONE = 0,  // sin hora válida (REQ-SIS-24)
    CLOCK_SOURCE_RTC,       // tomada del RTC al arrancar (REQ-SIS-23)
    CLOCK_SOURCE_NTP,       // sincronizada por NTP (REQ-SIS-21)
} clock_source_t;

typedef struct {
    clock_source_t source;
    time_t last_sync;       // última sincronización NTP (0 = nunca)
} clock_status_t;

// Aplica la zona horaria de los ajustes y toma la hora del RTC si es válida. `bus` es el I2C del BSP.
esp_err_t clock_init(i2c_master_bus_handle_t bus, uint8_t rtc_addr);

// Arranca SNTP. Se llama una vez; los servidores salen de los ajustes (REQ-SIS-21).
void clock_start_sntp(void);

// true si la hora del sistema es válida (tomada del RTC o del NTP).
bool clock_valid(void);
clock_status_t clock_status(void);
const char *clock_source_str(clock_source_t s);

// Aplica una regla POSIX de zona horaria (REQ-SIS-25).
void clock_apply_tz(const char *posix);
