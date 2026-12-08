// CCXBot · red: funciones internas compartidas entre net.c y portal.c
#pragma once

#include "esp_err.h"

esp_err_t net_portal_start(void);
void net_portal_stop(void);
// Lanza un escaneo de redes en segundo plano (si force o no hay resultados).
void net_portal_scan(bool force);
// WIFI_EVENT_SCAN_DONE: guarda los resultados para el portal.
void net_portal_scan_done(void);

esp_err_t net_save_credentials(const char *ssid, const char *pass);
void net_restart_soon(void);
// Una petición al portal o un dispositivo que se une cuentan como actividad (REQ-SIS-17).
void net_setup_activity(void);
