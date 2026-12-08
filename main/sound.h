// CCXBot · sonidos generados por el firmware (REQ-SIS-07, REQ-SIS-11, REQ-SIS-33, REQ-POM-12)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef enum {
    SOUND_TEST = 0,      // «Probar sonido» (AC-SIS-07)
    SOUND_INFO,          // notificación de información
    SOUND_WARNING,       // notificación de aviso
    SOUND_URGENT,        // notificación urgente
    SOUND_DIZZY,         // la cara se marea al agitar la placa (REQ-CAR-14)
    SOUND_POM_DONE,      // pomodoro completado: «bien hecho» (SPEC-007, REQ-POM-12)
    SOUND_POM_BACK,      // fin del descanso: «volvemos»
    SOUND_POM_CYCLE,     // fin del ciclo: algo más largo
} sound_id_t;

// Abre el altavoz (ES8311 a través del BSP) y arranca la tarea de sonido.
esp_err_t sound_init(int volume);
// Cambia el volumen (0-100). Con 0 no suena nada.
void sound_set_volume(int volume);
// Encola un sonido; no bloquea.
void sound_play(sound_id_t id);
// Está sonando algo o terminó hace menos de tail_ms: los micrófonos lo ignoran (REQ-PRE-05b).
bool sound_recent(uint32_t tail_ms);
