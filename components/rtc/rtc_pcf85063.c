// CCXBot · RTC PCF85063 (REQ-SIS-22, REQ-SIS-23, ADR-005)
// Mapa de registros de la hoja de datos del fabricante (NXP PCF85063A, sección 8): Control_1 en 0x00 y la hora en
// BCD de 0x04 (segundos, bit 7 = OS: oscilador parado) a 0x0A (año 00-99). Modo 24 h (Control_1 bit 1 = 0, por
// defecto).
#include "pcf85063.h"

#include <string.h>
#include "esp_log.h"

#define REG_CONTROL_1   0x00
#define REG_SECONDS     0x04
#define SECONDS_OS_BIT  0x80
#define I2C_TIMEOUT_MS  100

static const char *TAG = "rtc";
static i2c_master_dev_handle_t s_dev;

static uint8_t bcd2bin(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

esp_err_t pcf85063_init(i2c_master_bus_handle_t bus, uint8_t addr)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &s_dev);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "add device failed: %s", esp_err_to_name(err));
        return err;
    }
    uint8_t reg = REG_CONTROL_1, ctrl1 = 0;
    err = i2c_master_transmit_receive(s_dev, &reg, 1, &ctrl1, 1, I2C_TIMEOUT_MS);
    if (err == ESP_OK && (ctrl1 & 0x02)) {
        // Modo 12 h: se pasa a 24 h para que las horas sean BCD 0-23.
        uint8_t w[2] = {REG_CONTROL_1, (uint8_t)(ctrl1 & ~0x02)};
        err = i2c_master_transmit(s_dev, w, sizeof(w), I2C_TIMEOUT_MS);
    }
    return err;
}

esp_err_t pcf85063_read_utc(struct tm *out, bool *valid)
{
    uint8_t reg = REG_SECONDS, r[7];
    *valid = false;
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = i2c_master_transmit_receive(s_dev, &reg, 1, r, sizeof(r), I2C_TIMEOUT_MS);
    if (err != ESP_OK) {
        return err;
    }
    memset(out, 0, sizeof(*out));
    out->tm_sec = bcd2bin(r[0] & 0x7F);
    out->tm_min = bcd2bin(r[1] & 0x7F);
    out->tm_hour = bcd2bin(r[2] & 0x3F);
    out->tm_mday = bcd2bin(r[3] & 0x3F);
    out->tm_wday = r[4] & 0x07;
    out->tm_mon = bcd2bin(r[5] & 0x1F) - 1;
    out->tm_year = bcd2bin(r[6]) + 100;  // 2000-2099
    bool os = (r[0] & SECONDS_OS_BIT) != 0;
    bool sane = out->tm_sec < 60 && out->tm_min < 60 && out->tm_hour < 24 && out->tm_mday >= 1 &&
                out->tm_mday <= 31 && out->tm_mon >= 0 && out->tm_mon < 12;
    *valid = !os && sane;
    return ESP_OK;
}

esp_err_t pcf85063_write_utc(const struct tm *utc)
{
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    if (utc->tm_year < 100 || utc->tm_year > 199) {
        return ESP_ERR_INVALID_ARG;  // el PCF85063 solo guarda 2000-2099
    }
    uint8_t w[8] = {
        REG_SECONDS,
        bin2bcd((uint8_t)utc->tm_sec),  // bit 7 (OS) a 0
        bin2bcd((uint8_t)utc->tm_min),
        bin2bcd((uint8_t)utc->tm_hour),
        bin2bcd((uint8_t)utc->tm_mday),
        (uint8_t)utc->tm_wday,
        bin2bcd((uint8_t)(utc->tm_mon + 1)),
        bin2bcd((uint8_t)(utc->tm_year - 100)),
    };
    return i2c_master_transmit(s_dev, w, sizeof(w), I2C_TIMEOUT_MS);
}
