// CCXBot · PMU AXP2101: driver mínimo de lectura (REQ-BAS-10, ADR-003)
//
// Mapa de registros tomado de XPowersLib (MIT, Copyright (c) 2022 lewis he),
// src/REG/AXP2101Constants.h y src/XPowersAXP2101.tpp, en la copia de
// repos-referencias/ESP32-S3-Touch-AMOLED-1.75/examples/esp-idf/01_AXP2101.
// No se copia código: solo las direcciones y los bits documentados.
#include "pmu.h"

#include "esp_bit_defs.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "pmu";

#define REG_STATUS1             0x00  // bit5 VBUS good, bit3 batería presente
#define REG_STATUS2             0x01  // bits6:5 dirección de la corriente (01 = cargando), bits2:0 estado del cargador
#define REG_GAUGE_WDT_CTRL      0x18  // bit3 fuel gauge
#define REG_ADC_CHANNEL_CTRL    0x30  // bit0 VBAT, bit1 TS, bit2 VBUS, bit3 VSYS
#define REG_ADC_VBAT_H          0x34  // 14 bits en mV: H[5:0] + L[7:0]
#define REG_ADC_VBUS_H          0x38
#define REG_ADC_VSYS_H          0x3A
#define REG_BAT_DET_CTRL        0x68  // bit0 detección de batería
#define REG_BAT_PERCENT         0xA4

#define I2C_TIMEOUT_MS          50

static i2c_master_dev_handle_t s_dev;

static esp_err_t reg_read(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, buf, len, I2C_TIMEOUT_MS);
}

static esp_err_t reg_update(uint8_t reg, uint8_t set_mask, uint8_t clr_mask)
{
    uint8_t val;
    ESP_RETURN_ON_ERROR(reg_read(reg, &val, 1), TAG, "read 0x%02X", reg);
    uint8_t wr[2] = { reg, (uint8_t)((val | set_mask) & ~clr_mask) };
    return i2c_master_transmit(s_dev, wr, sizeof(wr), I2C_TIMEOUT_MS);
}

static esp_err_t read_adc14(uint8_t reg_h, uint16_t *mv)
{
    uint8_t b[2];
    ESP_RETURN_ON_ERROR(reg_read(reg_h, b, 2), TAG, "adc 0x%02X", reg_h);
    *mv = (uint16_t)(((b[0] & 0x3F) << 8) | b[1]);
    return ESP_OK;
}

esp_err_t pmu_init(i2c_master_bus_handle_t bus, uint8_t addr)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 400000,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &cfg, &s_dev), TAG, "add device");

    // Medidas de VBAT, VBUS y VSYS activas; TS desactivada (sin termistor en la placa).
    ESP_RETURN_ON_ERROR(reg_update(REG_ADC_CHANNEL_CTRL, BIT(0) | BIT(2) | BIT(3), BIT(1)), TAG, "adc ctrl");
    ESP_RETURN_ON_ERROR(reg_update(REG_BAT_DET_CTRL, BIT(0), 0), TAG, "bat det");
    ESP_RETURN_ON_ERROR(reg_update(REG_GAUGE_WDT_CTRL, BIT(3), 0), TAG, "gauge");
    ESP_LOGI(TAG, "AXP2101 ready at 0x%02X (TS measure disabled)", addr);
    return ESP_OK;
}

esp_err_t pmu_read(pmu_status_t *out)
{
    uint8_t st[2];
    ESP_RETURN_ON_ERROR(reg_read(REG_STATUS1, st, 2), TAG, "status");

    out->vbus_present = st[0] & BIT(5);
    out->battery_present = st[0] & BIT(3);
    out->charging = ((st[1] >> 5) & 0x03) == 0x01;
    out->charge_state = (pmu_charge_state_t)(st[1] & 0x07);

    out->vbus_mv = 0;
    out->battery_mv = 0;
    out->battery_percent = -1;
    ESP_RETURN_ON_ERROR(read_adc14(REG_ADC_VSYS_H, &out->vsys_mv), TAG, "vsys");
    if (out->vbus_present) {
        ESP_RETURN_ON_ERROR(read_adc14(REG_ADC_VBUS_H, &out->vbus_mv), TAG, "vbus");
    }
    if (out->battery_present) {
        uint8_t pct;
        ESP_RETURN_ON_ERROR(read_adc14(REG_ADC_VBAT_H, &out->battery_mv), TAG, "vbat");
        ESP_RETURN_ON_ERROR(reg_read(REG_BAT_PERCENT, &pct, 1), TAG, "percent");
        out->battery_percent = pct;
    }
    return ESP_OK;
}

const char *pmu_charge_state_str(pmu_charge_state_t state)
{
    switch (state) {
    case PMU_CHG_TRICKLE: return "trickle";
    case PMU_CHG_PRECHARGE: return "precharge";
    case PMU_CHG_CONSTANT_CURRENT: return "cc";
    case PMU_CHG_CONSTANT_VOLTAGE: return "cv";
    case PMU_CHG_DONE: return "done";
    case PMU_CHG_NOT_CHARGING: return "not-charging";
    default: return "unknown";
    }
}
