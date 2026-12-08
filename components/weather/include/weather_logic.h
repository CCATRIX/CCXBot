// CCXBot · clima: lógica pura (REQ-CLI-01..07, REQ-CLI-09). Sin ESP-IDF, con tests en host.
// Análisis del pronóstico de MET Norway (JSON, con cJSON), agrupación de símbolos, fechas HTTP e ISO 8601,
// planificación de descargas, caché binaria y país de Meteoalarm por zona horaria.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    WX_UNKNOWN = 0,
    WX_CLEAR,
    WX_PARTLY,   // poco nuboso («fair», «partlycloudy»)
    WX_CLOUDY,
    WX_FOG,
    WX_RAIN,
    WX_HEAVY_RAIN,
    WX_SLEET,
    WX_SNOW,
    WX_THUNDER,
    WX_KIND_COUNT
} wx_kind_t;

#define WX_HOURS 6
#define WX_DAYS  5
#define WX_DESC_MAX 28
#define WX_NAME_MAX 32

typedef struct {
    int64_t t;        // inicio del tramo (UTC, s)
    float temp;       // °C
    float precip;     // mm en la hora
    uint8_t kind;     // wx_kind_t
    bool night;
} wx_hour_t;

typedef struct {
    int64_t day;      // medianoche local del día (UTC, s)
    float tmin, tmax; // °C (de las temperaturas instantáneas del día)
    float precip;     // mm en el día
    uint8_t kind;
} wx_day_t;

#define WX_CACHE_VERSION 1

typedef struct {
    uint32_t version;         // WX_CACHE_VERSION
    float lat, lon;           // ubicación pedida
    int64_t fetched;          // hora de la descarga (UTC, s)
    int64_t updated;          // «updated_at» del servicio
    float temp, wind, wind_dir, humidity, precip1h;
    uint8_t kind;
    bool night;
    char desc[WX_DESC_MAX];   // descripción en inglés («Light rain»)
    int n_hours, n_days;
    wx_hour_t hours[WX_HOURS];
    wx_day_t days[WX_DAYS];
} wx_forecast_t;

// Símbolo de MET Norway («lightrainshowers_day») → grupo, noche y descripción en inglés (REQ-CLI-09).
wx_kind_t wx_kind_from_symbol(const char *code, bool *night);
void wx_describe(const char *code, char *out, size_t size);
const char *wx_kind_name(wx_kind_t k);

// Fechas: ISO 8601 («2026-12-07T01:00:00Z», «…+01:00») y HTTP («Mon, 07 Dec 2026 01:35:29 GMT») → UTC (s).
// Devuelven -1 si no se entiende.
int64_t wx_parse_iso8601(const char *s);
int64_t wx_parse_http_date(const char *s);
void wx_format_http_date(int64_t t, char *out, size_t size);
int64_t wx_days_from_civil(int y, unsigned m, unsigned d);

// Analiza el JSON «compact» (REQ-CLI-04). `now` es la hora actual (UTC); los días se cortan en la hora local
// (zona horaria del proceso: TZ). false si el JSON no es un pronóstico válido.
bool wx_parse_met(const char *json, size_t len, int64_t now, wx_forecast_t *out);

// Planificación (REQ-CLI-03): próximo intento tras un resultado.
//   ok:  max(expires, now + 10 min) (expires <= 0: now + 30 min)
//   error: espera creciente 1, 2, 5, 15 y 30 min según los fallos seguidos (1 = primer fallo).
int64_t wx_next_fetch(int64_t now, bool ok, int64_t expires, int consecutive_failures);
#define WX_MIN_INTERVAL_S  (10 * 60)
#define WX_ALERTS_INTERVAL_S (15 * 60)

// Caché (REQ-CLI-06)
bool wx_cache_valid(const wx_forecast_t *f, float lat, float lon);
#define WX_STALE_S (3 * 3600)

// Ubicación (REQ-CLI-01): latitud -90..90, longitud -180..180, redondeo a 4 decimales.
bool wx_location_valid(float lat, float lon);
float wx_round4(float v);

// País de Meteoalarm (nombre del feed, «spain») a partir de la zona horaria IANA (REQ-CLI-02); NULL si no hay.
const char *wx_country_from_tz(const char *tz_name);
bool wx_country_valid(const char *country);

// Franja de la temperatura mostrada (REQ-CLI-16): se calcula sobre el valor redondeado.
typedef enum { WX_TEMP_COLD, WX_TEMP_MILD, WX_TEMP_HOT } wx_temp_band_t;
#define WX_COLD_MAX_C 9   // <= 9 °C: frío
#define WX_HOT_MIN_C  25  // >= 25 °C: calor
wx_temp_band_t wx_temp_band(float temp_c);
