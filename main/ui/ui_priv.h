// CCXBot · interfaz: piezas compartidas entre las pantallas
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "notify.h"
#include "presence_logic.h"

extern const lv_font_t ccx_font_clock;  // Space Grotesk 112 px, solo dígitos (hora)
extern const lv_font_t ccx_font_title;  // Space Grotesk 32 px (títulos)
extern const lv_font_t ccx_font_body;   // IBM Plex Sans 22 px (texto)
extern const lv_font_t ccx_font_small;  // IBM Plex Sans 18 px (texto secundario)

// Pantalla principal con la fila Estado ↔ Inicio (REQ-SIS-08)
extern lv_obj_t *g_scr_main;

// Utilidades
lv_obj_t *ui_screen_new(void);
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *txt);
lv_obj_t *ui_button(lv_obj_t *parent, const char *txt, bool primary, lv_event_cb_t cb, void *user);
void ui_load(lv_obj_t *scr, lv_screen_load_anim_t anim);
void ui_show_main(lv_screen_load_anim_t anim);
// Hora local en texto; "--:--" si no es válida (REQ-SIS-24). fmt es de strftime.
void ui_format_time(char *out, size_t size, int64_t t, const char *fmt);

// Inicio y Estado (dentro de la fila)
void ui_home_create(lv_obj_t *tile);
void ui_home_tick(void);
void ui_home_weather(bool has, float temp, float humidity, bool stale);  // REQ-CLI-14
void ui_home_notify_changed(void);
void ui_home_gestures(lv_obj_t *tile);
void ui_status_create(lv_obj_t *tile);

// Cara (SPEC-004)
void ui_face_create(lv_obj_t *tile);
void ui_face_notify_changed(void);
void ui_face_alert(const notify_item_t *it);
void ui_status_tick(void);
void ui_face_wake(void);         // al encender la pantalla (REQ-PRE-03)
void ui_face_interaction(void);  // sonido o movimiento: reinicia el reposo de la cara
uint32_t ui_face_sleepy_ms(void);

// Presencia (SPEC-005), en la tarea de LVGL
void ui_presence_init(void);
void ui_presence_tick(void);
void ui_presence_event(pres_cause_t cause);
bool ui_presence_button(void);                 // true si el botón solo ha despertado la pantalla
bool ui_presence_notify(int prio, bool *sound); // false: de noche, sin banner ni reacción
bool ui_presence_is_off(void);
bool ui_presence_night(void);
void ui_goto_face(void);

// Clima: pantallas Ahora y Días (SPEC-006)
void ui_weather_create(lv_obj_t *now_tile, lv_obj_t *days_tile);
// Pomodoro (SPEC-007)
void ui_pomodoro_create(lv_obj_t *tile);
void ui_pomodoro_tick(void);
bool ui_pomodoro_focus(void);                         // trabajo en marcha (REQ-POM-14)
bool ui_pomodoro_keep_screen(void);                   // en su pantalla con uno en curso (REQ-NAV-02)
bool ui_on_face(void);                                // la cara está a la vista (SPEC-008)
void ui_return_to_face(void);                         // vuelve a la cara con transición suave (REQ-NAV-01)
bool ui_pomodoro_hold_notify(uint32_t seq, int prio); // true: guardada hasta el descanso (REQ-POM-15)
bool ui_pomodoro_quiet(void);                         // avisos sin tono (REQ-POM-15)
// Navegación por la fila
bool ui_main_tile_is(lv_obj_t *tile);
void ui_show_tile(lv_obj_t *tile);
void ui_weather_tick(void);

// Ajustes (REQ-SIS-11)
void ui_settings_open(void);
void ui_settings_tick(void);

// Configuración de red (REQ-SIS-16)
void ui_setup_sync(void);

// Notificaciones (REQ-SIS-33..35)
void ui_notify_open_center(void);
void ui_notify_open_detail(uint32_t seq);
void ui_notify_changed(void);
void ui_banner_show(uint32_t seq);
