// CCXBot · paleta (SPEC-002). Único fichero con colores literales (REQ-VIS-01, AC-VIS-01).
// Cada color lleva el nombre de su token.
#pragma once

#include "lvgl.h"

// Fondo: píxel apagado, siempre negro (REQ-VIS-02)
#define CCX_BG              lv_color_hex(0x000000)
// Superficies elevadas: navy-950 y navy-900 (REQ-VIS-02)
#define CCX_SURFACE         lv_color_hex(0x0B1C2E)  // navy-950
#define CCX_SURFACE_ALT     lv_color_hex(0x15304D)  // navy-900
// Borde decorativo: navy-700, nunca texto (REQ-VIS-07)
#define CCX_BORDER          lv_color_hex(0x2C5279)  // navy-700
// Principal y acento: naranja principal y variantes (REQ-VIS-03)
#define CCX_ACCENT          lv_color_hex(0xF28C28)  // orange-500
#define CCX_ACCENT_LIGHT    lv_color_hex(0xF7B470)  // orange-300
#define CCX_ACCENT_DEEP     lv_color_hex(0xD9741A)  // orange-600
// Texto (REQ-VIS-04)
#define CCX_TEXT            lv_color_hex(0xFFFFFF)  // white
#define CCX_TEXT_2          lv_color_hex(0xC9D3DE)  // navy-200
#define CCX_TEXT_MUTED      lv_color_hex(0x9AA6B4)  // navy-300: solo texto grande o iconos
// Estados (REQ-VIS-05)
#define CCX_OK              lv_color_hex(0x1C9468)  // green-600
#define CCX_WARN            lv_color_hex(0xB7791F)  // amber-600
#define CCX_ERROR           lv_color_hex(0xC2412D)  // red-600: solo iconos y texto grande
#define CCX_INFO            lv_color_hex(0xC9D3DE)  // navy-200
// Tiempo: tonos cielo y hielo (SPEC-002 enm. 1, REQ-VIS-08)
#define CCX_SKY             lv_color_hex(0x5AB4F0)  // sky: lluvia y frío
#define CCX_ICE             lv_color_hex(0xBFE6FF)  // ice: nieve

// Color de una prioridad de notificación (REQ-SIS-33): información, aviso, urgente.
#define CCX_PRIO_COLOR(p)   ((p) >= 2 ? CCX_ERROR : (p) == 1 ? CCX_WARN : CCX_INFO)
