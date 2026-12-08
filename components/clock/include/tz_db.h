// CCXBot · tabla de zonas horarias IANA → POSIX (REQ-SIS-05, REQ-SIS-16)
#pragma once

typedef struct {
    const char *name;   // nombre IANA, p. ej. "Europe/Madrid"
    const char *posix;  // regla POSIX para setenv("TZ"), p. ej. "CET-1CEST,M3.5.0,M10.5.0/3"
} tz_entry_t;

extern const tz_entry_t tz_db[];  // ordenada por nombre
extern const unsigned tz_db_count;

// Devuelve la regla POSIX de un nombre IANA, o NULL si no está en la tabla.
const char *tz_db_lookup(const char *name);
