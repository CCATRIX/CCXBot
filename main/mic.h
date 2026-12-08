// CCXBot · micrófonos (ES7210 por el BSP): nivel de sonido para la presencia (SPEC-005, REQ-PRE-04, REQ-PRE-05)
// Solo se calcula el nivel en dB: las muestras no se guardan, no van al log ni salen de la placa (REQ-PRE-05).
#pragma once
#include <stdbool.h>
#include "esp_err.h"

// Abre los micrófonos (comparten I2S0 con el altavoz: llamar después de sound_init) y arranca su tarea.
esp_err_t mic_start(float floor_db, int margin_db, int wake_ms);
void mic_set_params(int margin_db, int wake_ms);
// Sonido sostenido pendiente (true una vez por detección). Lo consume la interfaz.
bool mic_pop_sustained(void);

typedef struct {
    bool ok;
    float level_db;   // última ventana
    float floor_db;   // ruido de fondo aprendido
    int margin_db;
    int meter_ms;     // medidor de despertar
    int wake_ms;
    unsigned detections;
} mic_stats_t;
void mic_stats(mic_stats_t *out);
// Imprime nivel, fondo y medidor cada segundo (REQ-PRE-11).
void mic_meter(bool on);
