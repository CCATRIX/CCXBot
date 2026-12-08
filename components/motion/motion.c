// CCXBot · IMU QMI8658: driver mínimo propio (ADR-007) y detección de agitado (REQ-CAR-12, REQ-CAR-13)
// Registros de la hoja de datos del QMI8658 (los mismos que usan esp32-s3-weather y SensorLib, ambos MIT):
// WHO_AM_I 0x00 = 0x05; CTRL1 0x02 (bit 6: autoincremento de dirección); CTRL2 0x03 (rango y frecuencia del
// acelerómetro); CTRL7 0x08 (bit 0: acelerómetro encendido); AX_L..AZ_H 0x35..0x3A (little-endian); RESET 0x60 (0xB0).
#include "motion.h"

#include <stdatomic.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define REG_WHO_AM_I   0x00
#define REG_CTRL1      0x02
#define REG_CTRL2      0x03
#define REG_CTRL7      0x08
#define REG_AX_L       0x35
#define REG_RESET      0x60
#define WHO_AM_I_VALUE 0x05
#define CTRL2_4G_62HZ  0x17   // ±4 g (001 en bits 6:4) y 62,5 Hz (0111)
#define LSB_PER_G      8192.0f
#define PERIOD_MS      20     // 50 Hz

static const char *TAG = "motion";
static i2c_master_dev_handle_t s_dev;
static atomic_int s_event;  // shake_event_t pendiente
static bool s_ok;
static atomic_bool s_moved;
static atomic_int s_move_mg = (int)(MOVE_G_DEFAULT * 1000);
static atomic_int s_peak_mg;
static portMUX_TYPE s_acc_mux = portMUX_INITIALIZER_UNLOCKED;
static float s_acc[3];  // última aceleración (g) para la inclinación de los ojos (REQ-CAR-22)
static bool s_acc_ok;

static esp_err_t wr(uint8_t reg, uint8_t val)
{
    uint8_t b[2] = {reg, val};
    return i2c_master_transmit(s_dev, b, 2, 50);
}

static esp_err_t rd(uint8_t reg, uint8_t *out, size_t n)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, out, n, 50);
}

static void post(shake_event_t ev)
{
    atomic_store(&s_event, (int)ev);
}

static void motion_task(void *arg)
{
    shake_t sh;
    shake_init(&sh);
    int errors = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(PERIOD_MS));
        uint8_t d[6];
        if (rd(REG_AX_L, d, 6) != ESP_OK) {
            if (++errors == 10) {
                ESP_LOGW(TAG, "IMU not responding");
            }
            continue;
        }
        errors = 0;
        float g[3];
        for (int i = 0; i < 3; i++) {
            g[i] = (int16_t)(d[2 * i] | d[2 * i + 1] << 8) / LSB_PER_G;
        }
        sh.move_g = atomic_load(&s_move_mg) / 1000.0f;
        shake_event_t ev = shake_step(&sh, (uint32_t)(esp_timer_get_time() / 1000), g[0], g[1], g[2]);
        portENTER_CRITICAL(&s_acc_mux);
        s_acc[0] = g[0];
        s_acc[1] = g[1];
        s_acc[2] = g[2];
        s_acc_ok = true;
        portEXIT_CRITICAL(&s_acc_mux);
        int mg = (int)(sh.dev * 1000);
        if (mg > atomic_load(&s_peak_mg)) {
            atomic_store(&s_peak_mg, mg);
        }
        if (sh.moved) {
            ESP_LOGI(TAG, "moved (%.2f g)", (double)sh.dev);
            atomic_store(&s_moved, true);
        }
        if (ev != SHAKE_NONE) {
            ESP_LOGI(TAG, "shake %s", ev == SHAKE_START ? "start" : "end");
            post(ev);
        }
    }
}

esp_err_t motion_start(i2c_master_bus_handle_t bus, uint8_t addr)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &s_dev);
    uint8_t who = 0;
    if (err == ESP_OK) {
        wr(REG_RESET, 0xB0);
        vTaskDelay(pdMS_TO_TICKS(15));
        err = rd(REG_WHO_AM_I, &who, 1);
    }
    if (err != ESP_OK || who != WHO_AM_I_VALUE) {
        ESP_LOGW(TAG, "QMI8658 not found (err=%s, who=0x%02X): no shake detection", esp_err_to_name(err), who);
        return err != ESP_OK ? err : ESP_ERR_NOT_FOUND;
    }
    err = wr(REG_CTRL1, 0x40);
    if (err == ESP_OK) err = wr(REG_CTRL2, CTRL2_4G_62HZ);
    if (err == ESP_OK) err = wr(REG_CTRL7, 0x01);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "QMI8658 config failed: %s", esp_err_to_name(err));
        return err;
    }
    s_ok = true;
    xTaskCreate(motion_task, "motion", 3072, NULL, 4, NULL);
    ESP_LOGI(TAG, "QMI8658 ready (accelerometer ±4 g, 62.5 Hz)");
    return ESP_OK;
}

bool motion_available(void)
{
    return s_ok;
}

shake_event_t motion_pop_event(void)
{
    return (shake_event_t)atomic_exchange(&s_event, SHAKE_NONE);
}

bool motion_get_accel(float out[3])
{
    portENTER_CRITICAL(&s_acc_mux);
    bool ok = s_acc_ok;
    out[0] = s_acc[0];
    out[1] = s_acc[1];
    out[2] = s_acc[2];
    portEXIT_CRITICAL(&s_acc_mux);
    return ok;
}

bool motion_pop_moved(void)
{
    return atomic_exchange(&s_moved, false);
}

void motion_set_move_mg(int mg)
{
    atomic_store(&s_move_mg, mg);
}

float motion_take_peak(void)
{
    return atomic_exchange(&s_peak_mg, 0) / 1000.0f;
}

void motion_simulate(shake_event_t ev)
{
    post(ev);
}
