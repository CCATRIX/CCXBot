// CCXBot · clima: ubicación, descarga de pronóstico (MET Norway) y avisos (Meteoalarm) (SPEC-006)
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "weather_logic.h"

typedef enum {
    WEATHER_NO_LOCATION = 0,  // sin ubicación: no se pide nada (REQ-CLI-01)
    WEATHER_WAITING,          // esperando WiFi u hora válida
    WEATHER_FETCHING,
    WEATHER_OK,
    WEATHER_ERROR,            // último intento fallido (puede haber un dato anterior)
} weather_state_t;

typedef enum {
    ALERTS_NO_ZONE = 0,       // «Set alert zone»
    ALERTS_NO_SERVICE,        // país sin Meteoalarm (REQ-CLI-02)
    ALERTS_PENDING,           // aún sin consultar
    ALERTS_OK,
    ALERTS_ERROR,
} alerts_state_t;

#define WEATHER_NAME_MAX    24
#define WEATHER_COUNTRY_MAX 32
#define WEATHER_ZONE_MAX    48

typedef struct {
    bool has_location;
    float lat, lon;
    char name[WEATHER_NAME_MAX];
    char country[WEATHER_COUNTRY_MAX];   // vacío = deducido de la zona horaria
    char zone[WEATHER_ZONE_MAX];
} weather_config_t;

typedef struct {
    weather_state_t state;
    alerts_state_t alerts;
    int alerts_active;        // avisos en vigor en la zona
    bool has_data;            // hay pronóstico (descargado o de la caché)
    bool stale;               // más de 3 h (REQ-CLI-06)
    int64_t next_fetch, next_alerts;
    int last_http;            // último código HTTP del pronóstico (0 = error de red)
    int failures;
    char country[WEATHER_COUNTRY_MAX];  // país efectivo (o vacío)
} weather_status_t;

// Carga la configuración y la caché, y arranca la tarea de descargas. Requiere NVS y /storage montado.
esp_err_t weather_init(const char *cache_path);

// Contador que cambia con cada dato o estado nuevo: la interfaz lo consulta para redibujar.
uint32_t weather_version(void);
// Copia del último pronóstico; false si no hay.
bool weather_get(wx_forecast_t *out);
void weather_status(weather_status_t *out);
weather_config_t weather_config(void);

// Ajustes (REQ-CLI-01, REQ-CLI-02). Se guardan en NVS y piden una descarga.
esp_err_t weather_set_location(float lat, float lon, const char *name);
esp_err_t weather_clear_location(void);
// country: nombre del feed («spain») o "auto"; zone: EMMA_ID o parte del nombre; "" desactiva los avisos.
esp_err_t weather_set_alerts(const char *country, const char *zone);

// Fuerza una descarga (REQ-CLI-12). ESP_ERR_INVALID_STATE si la última fue hace menos de 1 min.
esp_err_t weather_fetch_now(void);
