// CCXBot · pomodoro: ajustes y contador del día en NVS (SPEC-007, REQ-POM-17, REQ-POM-18)
#pragma once
#include "esp_err.h"
#include "pomodoro_logic.h"

void pomodoro_cfg_load(pom_cfg_t *c);
esp_err_t pomodoro_cfg_save(const pom_cfg_t *c);
// Contador de hoy y su fecha (AAAAMMDD)
void pomodoro_today_load(int *today, int32_t *day);
esp_err_t pomodoro_today_save(int today, int32_t day);
