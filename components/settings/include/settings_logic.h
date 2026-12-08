// CCXBot · ajustes: tipos, valores por defecto y validación. Lógica pura, probada en host (REQ-SIS-04..06).
#pragma once

#include <stdbool.h>
#include <stddef.h>

// Versión del esquema de ajustes guardado en NVS. Si cambia el significado de una clave, se sube (REQ-SIS-04).
#define SETTINGS_SCHEMA_VERSION 1

#define SETTINGS_TZ_NAME_MAX   48
#define SETTINGS_TZ_POSIX_MAX  64
#define SETTINGS_NTP_MAX       64

#define SETTINGS_BRIGHTNESS_MIN 10
#define SETTINGS_BRIGHTNESS_MAX 100
#define SETTINGS_VOLUME_MIN     0
#define SETTINGS_VOLUME_MAX     100

typedef struct {
    int brightness;                        // % (REQ-SIS-05)
    int volume;                            // %; 0 = silencio (REQ-SIS-05)
    char tz_name[SETTINGS_TZ_NAME_MAX];    // nombre IANA (REQ-SIS-05)
    char tz_posix[SETTINGS_TZ_POSIX_MAX];  // regla POSIX equivalente
    char ntp_server[SETTINGS_NTP_MAX];     // servidor NTP principal (REQ-SIS-21)
} settings_t;

// Valores por defecto (REQ-SIS-05).
void settings_defaults(settings_t *s);

bool settings_brightness_valid(int v);
bool settings_volume_valid(int v);
// Nombre IANA no vacío con caracteres de nombre de zona, y regla POSIX no vacía e imprimible.
bool settings_tz_valid(const char *name, const char *posix);
// Nombre de host: 1-63 caracteres, letras, dígitos, '.' y '-'.
bool settings_ntp_valid(const char *host);

// Corrige un conjunto leído de NVS: cada campo inválido vuelve a su valor por defecto. Devuelve cuántos campos
// se corrigieron (REQ-SIS-06).
int settings_sanitize(settings_t *s);

// Copia segura con terminador (trunca si no cabe). Devuelve false si truncó.
bool settings_copy_str(char *dst, size_t dst_size, const char *src);
