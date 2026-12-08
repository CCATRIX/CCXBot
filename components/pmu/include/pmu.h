// CCXBot · PMU AXP2101: driver mínimo de lectura (REQ-BAS-10, ADR-003)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

typedef enum {
    PMU_CHG_TRICKLE = 0,
    PMU_CHG_PRECHARGE = 1,
    PMU_CHG_CONSTANT_CURRENT = 2,
    PMU_CHG_CONSTANT_VOLTAGE = 3,
    PMU_CHG_DONE = 4,
    PMU_CHG_NOT_CHARGING = 5,
} pmu_charge_state_t;

typedef struct {
    bool vbus_present;          // USB conectado y válido
    uint16_t vbus_mv;           // 0 si no hay VBUS
    uint16_t vsys_mv;           // tensión del sistema
    bool battery_present;
    uint16_t battery_mv;        // 0 si no hay batería
    int battery_percent;        // -1 si no hay batería
    bool charging;
    pmu_charge_state_t charge_state;
} pmu_status_t;

// Registra el AXP2101 en el bus compartido, activa las medidas ADC y desactiva la medida del pin TS:
// la placa no tiene termistor y, si no, la carga falla (docs/hardware.md).
esp_err_t pmu_init(i2c_master_bus_handle_t bus, uint8_t addr);

esp_err_t pmu_read(pmu_status_t *out);

const char *pmu_charge_state_str(pmu_charge_state_t state);
