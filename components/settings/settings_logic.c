// CCXBot · ajustes: valores por defecto y validación (REQ-SIS-04..06). Sin dependencias de ESP-IDF.
#include "settings_logic.h"

#include <ctype.h>
#include <string.h>

#define DEFAULT_TZ_NAME  "Europe/Madrid"
#define DEFAULT_TZ_POSIX "CET-1CEST,M3.5.0,M10.5.0/3"
#define DEFAULT_NTP      "pool.ntp.org"

bool settings_copy_str(char *dst, size_t dst_size, const char *src)
{
    if (dst_size == 0) {
        return false;
    }
    size_t n = strlen(src);
    bool fits = n < dst_size;
    if (!fits) {
        n = dst_size - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
    return fits;
}

void settings_defaults(settings_t *s)
{
    memset(s, 0, sizeof(*s));
    s->brightness = 80;
    s->volume = 40;
    settings_copy_str(s->tz_name, sizeof(s->tz_name), DEFAULT_TZ_NAME);
    settings_copy_str(s->tz_posix, sizeof(s->tz_posix), DEFAULT_TZ_POSIX);
    settings_copy_str(s->ntp_server, sizeof(s->ntp_server), DEFAULT_NTP);
}

bool settings_brightness_valid(int v)
{
    return v >= SETTINGS_BRIGHTNESS_MIN && v <= SETTINGS_BRIGHTNESS_MAX;
}

bool settings_volume_valid(int v)
{
    return v >= SETTINGS_VOLUME_MIN && v <= SETTINGS_VOLUME_MAX;
}

static bool bounded(const char *s, size_t max)
{
    size_t n = strnlen(s, max);
    return n > 0 && n < max;
}

bool settings_tz_valid(const char *name, const char *posix)
{
    if (!bounded(name, SETTINGS_TZ_NAME_MAX) || !bounded(posix, SETTINGS_TZ_POSIX_MAX)) {
        return false;
    }
    for (const char *p = name; *p; p++) {
        if (!(isalnum((unsigned char)*p) || *p == '/' || *p == '_' || *p == '-' || *p == '+')) {
            return false;
        }
    }
    for (const char *p = posix; *p; p++) {
        if (!isprint((unsigned char)*p) || *p == ' ') {
            return false;
        }
    }
    return true;
}

bool settings_ntp_valid(const char *host)
{
    size_t n = strnlen(host, SETTINGS_NTP_MAX);
    if (n == 0 || n > 63) {
        return false;
    }
    for (const char *p = host; *p; p++) {
        if (!(isalnum((unsigned char)*p) || *p == '.' || *p == '-')) {
            return false;
        }
    }
    return host[0] != '.' && host[0] != '-';
}

int settings_sanitize(settings_t *s)
{
    settings_t d;
    settings_defaults(&d);
    int fixed = 0;
    if (!settings_brightness_valid(s->brightness)) {
        s->brightness = d.brightness;
        fixed++;
    }
    if (!settings_volume_valid(s->volume)) {
        s->volume = d.volume;
        fixed++;
    }
    // Las cadenas pueden venir sin terminador si NVS está corrupta: se fuerza antes de validar.
    s->tz_name[SETTINGS_TZ_NAME_MAX - 1] = '\0';
    s->tz_posix[SETTINGS_TZ_POSIX_MAX - 1] = '\0';
    s->ntp_server[SETTINGS_NTP_MAX - 1] = '\0';
    if (!settings_tz_valid(s->tz_name, s->tz_posix)) {
        memcpy(s->tz_name, d.tz_name, sizeof(s->tz_name));
        memcpy(s->tz_posix, d.tz_posix, sizeof(s->tz_posix));
        fixed++;
    }
    if (!settings_ntp_valid(s->ntp_server)) {
        memcpy(s->ntp_server, d.ntp_server, sizeof(s->ntp_server));
        fixed++;
    }
    return fixed;
}
