// CCXBot · avisos de batería baja: lógica pura, probada en host (REQ-SIS-37)
#pragma once

#include <stdbool.h>

typedef struct {
    int level;  // 0 = ninguno publicado en esta descarga; 1 = «aviso» publicado; 2 = «urgente» publicado
} battery_alert_t;

// Devuelve la prioridad que hay que publicar ahora (1 = aviso, 2 = urgente) o 0 si nada.
// Con USB o sin batería, la descarga termina y el estado vuelve a 0 (una vez por descarga).
int battery_alert_step(battery_alert_t *st, bool battery_present, bool usb_power, int percent);
