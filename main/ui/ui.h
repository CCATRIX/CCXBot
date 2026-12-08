// CCXBot · interfaz: pantallas, navegación y notificaciones en pantalla (REQ-SIS-08..15, REQ-SIS-33..35)
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "lvgl.h"
#include "presence_logic.h"

// Crea todas las pantallas. Se llama con el lock de pantalla tomado (REQ-CON-04).
void ui_init(void);

// Vuelve a la pantalla de Inicio desde cualquier tarea (REQ-SIS-15). No toma el lock: lo atiende el temporizador
// de la interfaz.
void ui_request_home(void);
// Prueba de la consola (AC-SIS-08): desliza a la otra pantalla de la fila con animación y mide los fps en el log.
void ui_request_swipe(void);
// Muestra la pantalla `col` de la fila (0 Estado, 1 Cara, 2 Pomodoro, 3 Reloj, 4 Ahora, 5 Días), sin animación (REQ-CLI-13)
void ui_request_tile(int col);
// Captura la pantalla activa en RGB565 en la tarea de LVGL; NULL si no llega a tiempo. Se libera con
// lv_draw_buf_destroy() con el lock tomado (REQ-CLI-13).
lv_draw_buf_t *ui_snapshot_take(uint32_t timeout_ms);

// Cara (SPEC-004, consola de pruebas): llamar con bsp_display_lock tomado.
void ui_face_set(int expr, uint32_t duration_ms);  // duración 0 = fija hasta ui_face_auto
void ui_face_auto(void);
void ui_face_idle_times(uint32_t bored_s, uint32_t sleepy_s);
void ui_face_bench(void);
void ui_face_quirk(int quirk);           // face_quirk_t
void ui_face_look(float gx, float gy);   // -1..1
// Pomodoro (SPEC-007, consola REQ-POM-19): llamar con bsp_display_lock tomado
bool ui_pomodoro_command(const char *cmd);  // start|pause|resume|stop|skip
bool ui_pomodoro_set(const char *key, const char *value);
void ui_pomodoro_test(uint32_t work_s, uint32_t short_s, uint32_t long_s, int cycle);  // 0 = tiempos normales
void ui_pomodoro_status(void);
// Concentración durante el trabajo del pomodoro (SPEC-007, REQ-POM-11)
void ui_face_focus(bool on);
// Inclinación (SPEC-004, enmienda 3)
void ui_face_tilt_status(void);
void ui_face_tilt_enable(bool on);
void ui_face_tilt_map(int x_axis, int x_sign, int y_axis, int y_sign);

// Presencia (SPEC-005). ui_presence_start_mic después de sound_init (comparten I2S0).
esp_err_t ui_presence_start_mic(void);
// Consola (REQ-PRE-11): con bsp_display_lock tomado salvo ui_presence_request_screen y ui_presence_status.
typedef struct {
    pres_cfg_t cfg;
    bool off, night, test;
    uint32_t idle_ms, off_after_ms;
    pres_cause_t cause;
    uint32_t offs, wakes, renders;
    uint32_t touch_idle_ms;  // SPEC-008: sin tocar la pantalla
    bool on_face, nav_exempt;
} ui_presence_status_t;
void ui_presence_status(ui_presence_status_t *out);
void ui_presence_request_screen(bool on);
bool ui_presence_set(const char *key, const char *value);
// Tiempos de prueba solo en RAM: sleepy a los sleepy_s y apagado a los off_s de reposo; (0, 0) los devuelve.
void ui_presence_test(uint32_t sleepy_s, uint32_t off_s);
