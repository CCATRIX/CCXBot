// CCXBot · parámetros de la aplicación. Único sitio con pines y direcciones fuera del BSP (REQ-CON-03).
#pragma once

#include "driver/gpio.h"

// Botón BOOT: el BSP no expone botones (BSP_CAPS_BUTTONS=0). Nivel bajo = pulsado (docs/hardware.md). REQ-SIS-15
#define CCX_PIN_BOOT_BUTTON         GPIO_NUM_0

// Dispositivos que deben responder en el bus I2C compartido (docs/hardware.md, variante sin GNSS). REQ-BAS-07
#define CCX_I2C_EXPECTED_DEVICES { \
    { 0x18, "ES8311" },   \
    { 0x20, "TCA9554" },  \
    { 0x34, "AXP2101" },  \
    { 0x40, "ES7210" },   \
    { 0x51, "PCF85063" }, \
    { 0x5A, "CST9217" },  \
    { 0x6B, "QMI8658" },  \
}

// bsp_display_lock(timeout_ms): en esp_lvgl_adapter, 0 = no esperar; un negativo (convertido a int32) = esperar
// siempre (docs/hardware.md, punto 12). REQ-CON-04
#define CCX_DISPLAY_LOCK_WAIT_FOREVER ((uint32_t)-1)

// Orientación fija (enmienda 2 de la SPEC-004, REQ-CAR-19): la placa se usa con el USB abajo y los botones arriba,
// girada 90° respecto a la orientación del BSP. El panel se queda como lo configura el BSP y el giro se hace por
// software al enviar cada trozo (main/display_bus.c explica por qué no por hardware).
#define CCX_DISPLAY_ROTATION        90     // 0, 90, 180 o 270

// Direcciones I2C de la PMU y el RTC (docs/hardware.md). REQ-SIS-22, REQ-SIS-26
#define CCX_PMU_I2C_ADDR            0x34
#define CCX_IMU_I2C_ADDR            0x6B   // QMI8658 (docs/hardware.md, REQ-CAR-12)
// Ejes del QMI8658 → ejes de la pantalla girada (REQ-CAR-19, REQ-CAR-20): {eje x, eje y, signo x, signo y}.
// Comprobado en la placa el 2026-12-07 con `face tilt`: levantar el borde derecho lleva los ojos a la izquierda y
// levantar el de arriba (botones), hacia abajo.
#define CCX_TILT_MAP                {0, 1, 1, 1}
#define CCX_RTC_I2C_ADDR            0x51

// Periodos (REQ-SIS-26, REQ-SIS-27)
#define CCX_PMU_PERIOD_MS           5000
#define CCX_DIAG_PERIOD_MS          60000

// Fichero de notificaciones en la partición `storage` (REQ-SIS-29)
#define CCX_STORAGE_MOUNT           "/storage"
#define CCX_STORAGE_PARTITION       "storage"
#define CCX_NOTIFY_FILE             CCX_STORAGE_MOUNT "/notify.bin"
#define CCX_WEATHER_FILE            CCX_STORAGE_MOUNT "/weather.bin"   // caché del pronóstico (REQ-CLI-06)
