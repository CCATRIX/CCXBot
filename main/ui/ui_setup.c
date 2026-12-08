// CCXBot · pantalla de configuración de la red: QR y contraseña (REQ-SIS-16, REQ-SIS-17, REQ-SIS-19)
#include <stdio.h>
#include <string.h>
#include "net.h"
#include "strings.h"
#include "theme.h"
#include "ui_priv.h"

#define QR_SIZE 190

static lv_obj_t *s_scr;
static lv_obj_t *s_qr;
static lv_obj_t *s_net;
static lv_obj_t *s_pass;
static lv_obj_t *s_close;
static bool s_shown;
static char s_qr_text[96];

static void close_cb(lv_event_t *e)
{
    net_setup_stop();  // ui_setup_sync vuelve a Inicio
}

static void create(void)
{
    s_scr = ui_screen_new();
    lv_obj_t *title = ui_label(s_scr, &ccx_font_title, CCX_ACCENT, STR_SETUP_TITLE);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 34);

    lv_obj_t *hint = ui_label(s_scr, &ccx_font_small, CCX_TEXT_2, STR_SETUP_SCAN);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 78);

    // El QR necesita fondo claro para leerse: es el único blanco grande de la interfaz.
    s_qr = lv_qrcode_create(s_scr);
    lv_qrcode_set_size(s_qr, QR_SIZE);
    lv_qrcode_set_dark_color(s_qr, CCX_BG);
    lv_qrcode_set_light_color(s_qr, CCX_TEXT);
    lv_qrcode_set_quiet_zone(s_qr, true);
    lv_obj_align(s_qr, LV_ALIGN_CENTER, 0, -10);

    // REQ-SIS-19: la contraseña de la red de configuración sí se muestra (está pensada para leerse).
    s_net = ui_label(s_scr, &ccx_font_small, CCX_TEXT, "");
    lv_obj_align(s_net, LV_ALIGN_CENTER, 0, 104);
    s_pass = ui_label(s_scr, &ccx_font_body, CCX_ACCENT_LIGHT, "");
    lv_obj_align(s_pass, LV_ALIGN_CENTER, 0, 132);

    s_close = ui_button(s_scr, STR_SETUP_CLOSE, false, close_cb, NULL);
    lv_obj_align(s_close, LV_ALIGN_BOTTOM_MID, 0, -30);
}

static void show(const net_status_t *ns)
{
    if (!s_scr) {
        create();
    }
    // Formato estándar de QR de WiFi: el móvil se une sin escribir nada.
    snprintf(s_qr_text, sizeof(s_qr_text), "WIFI:T:WPA;S:%s;P:%s;;", ns->ap_ssid, ns->ap_pass);
    lv_qrcode_update(s_qr, s_qr_text, strlen(s_qr_text));
    lv_label_set_text_fmt(s_net, STR_SETUP_NETWORK_FMT, ns->ap_ssid);
    lv_label_set_text_fmt(s_pass, STR_SETUP_PASS_FMT, ns->ap_pass);
    // Sin red guardada no hay a dónde volver: no se puede cerrar (REQ-SIS-16).
    if (ns->setup_first_time) {
        lv_obj_add_flag(s_close, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(s_close, LV_OBJ_FLAG_HIDDEN);
    }
    ui_load(s_scr, LV_SCR_LOAD_ANIM_FADE_IN);
}

void ui_setup_sync(void)
{
    // La pantalla sigue al estado de la red: se abre al activarse el modo de configuración y se cierra al
    // terminar (por «Close», por los 10 minutos sin actividad o por la tecla BOOT, REQ-SIS-17).
    net_status_t ns;
    net_status(&ns);
    if (ns.setup_active && !s_shown) {
        s_shown = true;
        show(&ns);
    } else if (!ns.setup_active && s_shown) {
        s_shown = false;
        if (lv_screen_active() == s_scr) {
            ui_show_main(LV_SCR_LOAD_ANIM_FADE_IN);
        }
    } else if (ns.setup_active && s_shown && ns.setup_first_time && lv_screen_active() != s_scr) {
        lv_screen_load(s_scr);  // sin red guardada, la configuración no se abandona
    }
}
