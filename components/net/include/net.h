// CCXBot · WiFi: estación, reintentos y modo de configuración con portal cautivo (REQ-SIS-16..20)
#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "net_logic.h"

typedef enum {
    NET_STATE_NO_CONFIG = 0,  // sin red guardada
    NET_STATE_CONNECTING,     // intentando conectar o reintentando (REQ-SIS-18)
    NET_STATE_CONNECTED,      // con IP
} net_state_t;

typedef struct {
    net_state_t state;
    bool setup_active;                    // modo de configuración activo (REQ-SIS-16)
    bool setup_first_time;                // abierto porque no hay red guardada: no se cierra solo
    char ssid[NET_SSID_MAX + 1];          // red guardada (nunca la contraseña, REQ-SIS-19)
    char ip[16];
    int rssi;                             // dBm, 0 si no hay conexión
    char ap_ssid[NET_SSID_MAX + 1];       // red de configuración, p. ej. "CCXBot-1A2B"
    char ap_pass[NET_AP_PASS_LEN + 1];    // su contraseña: se muestra en pantalla a propósito
} net_status_t;

// Inicializa WiFi (el bucle de eventos por defecto y NVS ya deben existir). Con red guardada, conecta en segundo
// plano; sin ella, abre el modo de configuración (REQ-SIS-02, REQ-SIS-16).
esp_err_t net_init(void);

void net_status(net_status_t *out);

// Abre el modo de configuración: red propia, DNS y portal. Pausa los reintentos (REQ-SIS-17).
esp_err_t net_setup_start(void);
// Cierra el modo de configuración y reanuda los reintentos (REQ-SIS-17).
void net_setup_stop(void);
