// CCXBot · avisos de Meteoalarm: análisis en streaming del feed Atom/CAP de un país (REQ-CLI-07). Lógica pura.
// Los feeds van de 1 KB a 2,7 MB (Alemania): se procesan aviso a aviso según llegan, sin guardarlos enteros.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WX_ALERT_TITLE_MAX 64
#define WX_ALERT_AREA_MAX  48
#define WX_ALERT_ID_MAX    96
#define WX_ALERTS_MAX      8

typedef struct {
    char id[WX_ALERT_ID_MAX];       // identificador CAP
    char title[WX_ALERT_TITLE_MAX]; // «Yellow Rain Warning issued for Spain - Sol y Guadalhorce» → sin « issued…»
    char area[WX_ALERT_AREA_MAX];   // nombre de la zona
    char code[16];                  // EMMA_ID
    char severity[12];              // Minor, Moderate, Severe, Extreme
    int64_t onset, expires;         // UTC (s); onset = effective si no hay onset
    int64_t sent;                   // emisión: entre dos versiones del mismo aviso gana la más reciente
} wx_alert_t;

typedef struct {
    char *buf;           // búfer de trabajo (lo da quien llama: PSRAM en la placa)
    size_t cap, len;
    char zone[48];       // zona configurada: EMMA_ID exacto o parte del nombre (sin mayúsculas)
    int64_t now;
    int entries;         // entradas vistas
    int n;               // avisos que cumplen
    wx_alert_t alerts[WX_ALERTS_MAX];
} wx_alerts_parser_t;

void wx_alerts_begin(wx_alerts_parser_t *p, char *buf, size_t cap, const char *zone, int64_t now);
// Añade un trozo del feed. Devuelve false si una sola entrada no cabe en el búfer (se descarta y sigue).
bool wx_alerts_feed(wx_alerts_parser_t *p, const char *data, size_t len);

// Prioridad de notificación por severidad CAP (0 info, 1 aviso, 2 urgente) (REQ-CLI-07).
int wx_alert_prio(const char *severity);
// ¿La zona configurada coincide con la del aviso?
bool wx_alert_zone_match(const char *zone, const char *code, const char *area);
