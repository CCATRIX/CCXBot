// CCXBot · movimiento: IMU QMI8658, agitado y «movida» (REQ-CAR-12, REQ-CAR-13, REQ-PRE-06)
#pragma once
#include <stdbool.h>
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "shake.h"

// Arranca la lectura del IMU a 50 Hz en su propia tarea. Si el IMU no responde, devuelve error y la cara sigue
// sin reacción al agitado (REQ-CAR-13).
esp_err_t motion_start(i2c_master_bus_handle_t bus, uint8_t addr);
bool motion_available(void);
// Evento pendiente de agitado (SHAKE_START o SHAKE_END), o SHAKE_NONE. Lo consume la interfaz.
shake_event_t motion_pop_event(void);
// «Movida» pendiente (REQ-PRE-06): true una vez por detección. La consume la interfaz.
bool motion_pop_moved(void);
// Umbral de «movida» en mg (REQ-PRE-10).
void motion_set_move_mg(int mg);
// Mayor desviación (g) desde la última llamada (diagnóstico de la consola).
float motion_take_peak(void);
// Última aceleración (g, ejes del sensor) para la inclinación de los ojos (REQ-CAR-22). false si aún no hay.
bool motion_get_accel(float out[3]);
// Simulación desde la consola (AC-CAR-11): sin IMU real.
void motion_simulate(shake_event_t ev);
