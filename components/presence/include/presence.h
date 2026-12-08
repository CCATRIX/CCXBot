// CCXBot · presencia: ajustes en NVS, espacio `presence` con claves tipadas (SPEC-005, REQ-PRE-10)
#pragma once
#include "esp_err.h"
#include "presence_logic.h"

// Lee los ajustes (por defecto los que falten; los fuera de rango, corregidos con aviso en el log) y el último
// ruido de fondo aprendido (PRES_FLOOR_DEFAULT si no hay).
void presence_cfg_load(pres_cfg_t *cfg, float *floor_db);
esp_err_t presence_cfg_save(const pres_cfg_t *cfg);
esp_err_t presence_floor_save(float floor_db);
