// CCXBot · ajustes persistentes en NVS (REQ-SIS-04..07). Único acceso a NVS para ajustes.
#pragma once

#include "esp_err.h"
#include "settings_logic.h"

// Carga los ajustes de NVS. Lo que falte o sea inválido toma su valor por defecto, con un aviso en el log
// (REQ-SIS-06). No falla por datos corruptos: solo si NVS no se puede abrir.
esp_err_t settings_init(void);

// Copia de los ajustes actuales (thread-safe).
settings_t settings_get(void);

// Cambian un ajuste. Con persist=false solo se actualiza en memoria (p. ej. mientras se arrastra un control);
// con persist=true se guarda en NVS (REQ-SIS-07). Devuelven ESP_ERR_INVALID_ARG si el valor no es válido.
esp_err_t settings_set_brightness(int v, bool persist);
esp_err_t settings_set_volume(int v, bool persist);
esp_err_t settings_set_tz(const char *name, const char *posix);
esp_err_t settings_set_ntp(const char *host);
