// CCXBot · orientación de la pantalla y del táctil (REQ-CAR-19). Implementación en main/display_bus.c.
#pragma once
#include <stdbool.h>
#include "esp_err.h"

typedef struct {
    int rotation;  // 0, 90, 180, 270: giro por software en el envío al panel
    int touch_swap, touch_mx, touch_my;  // -1 = según el giro; 0/1 = forzado (pruebas)
} display_orient_t;

display_orient_t display_orient_get(void);
// Cambia la orientación en caliente (consola). Llamar con bsp_display_lock tomado y redibujar después.
esp_err_t display_orient_set(const display_orient_t *o);
// Imagen del panel encendida o apagada (REQ-PRE-02). En la tarea de LVGL, entre dos refrescos.
esp_err_t display_panel_on(bool on);
