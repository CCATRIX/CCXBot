// CCXBot · consola de pruebas por USB Serial/JTAG (AC-SIS-14, AC-SIS-19)
// Órdenes:
//   notify <info|warning|urgent> <título> [detalle...]   publica una notificación de prueba
//   notify-id <id> <info|warning|urgent> <título> [expira_en_s]   con identificador (actualización y caducidad)
//   settings                                             muestra los ajustes
//   swipe [n]                                            desliza Inicio ↔ Estado n veces y mide los fps
//   face <expresión> [s] | auto | idle <aburrido_s> <dormido_s> | shake <on|off> | look <x> <y> | quirk <gesto> | bench | tilt [on|off|map …]   cara (SPEC-004)
//   display [rot <grados> | touch <swap> <mx> <my> | touchlog]   orientación (REQ-CAR-19)
//   setup [on|off]                                       abre o cierra la configuración de red
//   mem                                                  memoria interna (libre, mínimo, bloque mayor) y PSRAM
//   weather [fetch]                                      estado del clima o descarga inmediata (REQ-CLI-12)
//   location <lat> <lon> [nombre...] | clear              ubicación del clima (REQ-CLI-01)
//   alerts <país|auto> <zona...> | off                    zona de avisos de Meteoalarm (REQ-CLI-02)
//   tile <0..5>                                          muestra una pantalla de la fila (REQ-CLI-13)
//   pomodoro [start|pause|resume|stop|skip|set k v|test w s l [ciclo]|test off]   pomodoro (SPEC-007)
//   snap                                                 vuelca la pantalla activa en base64 (REQ-CLI-13)
//   presence [set <clave> <valor> | test <sleepy_s> <off_s> | test off | meter on|off]   presencia (REQ-PRE-11)
//   screen <on|off>                                      enciende o apaga la pantalla (REQ-PRE-11)
#include "console.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_console.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/ui.h"
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "display_orient.h"
#include "face_anim.h"
#include "face_geom.h"
#include "motion.h"
#include "net.h"
#include "notify.h"
#include "settings.h"
#include "lvgl.h"
#include "mbedtls/base64.h"
#include "weather.h"
#include "mic.h"

static const char *TAG = "console";

static int parse_prio(const char *s)
{
    if (!strcmp(s, "info")) return NOTIFY_PRIO_INFO;
    if (!strcmp(s, "warning")) return NOTIFY_PRIO_WARNING;
    if (!strcmp(s, "urgent")) return NOTIFY_PRIO_URGENT;
    return -1;
}

static void join(char *out, size_t size, int argc, char **argv, int from)
{
    out[0] = '\0';
    for (int i = from; i < argc; i++) {
        strlcat(out, argv[i], size);
        if (i + 1 < argc) {
            strlcat(out, " ", size);
        }
    }
}

static int cmd_notify(int argc, char **argv)
{
    int p = argc >= 3 ? parse_prio(argv[1]) : -1;
    if (p < 0) {
        printf("usage: notify <info|warning|urgent> <title> [detail...]\n");
        return 1;
    }
    char detail[NOTIFY_DETAIL_MAX];
    join(detail, sizeof(detail), argc, argv, 3);
    notify_post("console", "", (notify_prio_t)p, argv[2], detail, 0);
    return 0;
}

static int cmd_notify_id(int argc, char **argv)
{
    int p = argc >= 4 ? parse_prio(argv[2]) : -1;
    if (p < 0) {
        printf("usage: notify-id <id> <info|warning|urgent> <title> [expires_in_s]\n");
        return 1;
    }
    int64_t expires = argc >= 5 ? (int64_t)time(NULL) + atoi(argv[4]) : 0;
    notify_post("console", argv[1], (notify_prio_t)p, argv[3], "", expires);
    return 0;
}

static int cmd_settings(int argc, char **argv)
{
    settings_t s = settings_get();
    printf("brightness=%d volume=%d tz=%s (%s) ntp=%s\n", s.brightness, s.volume, s.tz_name, s.tz_posix,
           s.ntp_server);
    return 0;
}

static int cmd_swipe(int argc, char **argv)
{
    int n = argc >= 2 ? atoi(argv[1]) : 4;
    for (int i = 0; i < n; i++) {
        ui_request_swipe();
        vTaskDelay(pdMS_TO_TICKS(1200));
    }
    return 0;
}

static int cmd_face(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: face <neutral|blink|sleepy|bored|surprised|sad|happy|dizzy> [seconds] | auto | "
               "idle <bored_s> <sleepy_s> | shake <on|off> | look <x> <y> | quirk <name> | bench | "
               "tilt [on|off|map <x_axis> <sign> <y_axis> <sign>]\n");
        return 1;
    }
    int r = 0;
    bsp_display_lock((uint32_t)-1);
    if (!strcmp(argv[1], "auto")) {
        ui_face_auto();
    } else if (!strcmp(argv[1], "idle") && argc >= 4) {
        ui_face_idle_times((uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]));
    } else if (!strcmp(argv[1], "shake") && argc >= 3) {
        motion_simulate(!strcmp(argv[2], "on") ? SHAKE_START : SHAKE_END);  // AC-CAR-11: sin agitar la placa
    } else if (!strcmp(argv[1], "bench")) {
        ui_face_bench();
    } else if (!strcmp(argv[1], "tilt")) {
        // Enmienda 3: face tilt | face tilt on|off | face tilt map <eje_x> <±1> <eje_y> <±1>
        if (argc >= 3 && (!strcmp(argv[2], "on") || !strcmp(argv[2], "off"))) {
            ui_face_tilt_enable(!strcmp(argv[2], "on"));
        } else if (argc >= 7 && !strcmp(argv[2], "map")) {
            ui_face_tilt_map(atoi(argv[3]), atoi(argv[4]) < 0 ? -1 : 1, atoi(argv[5]), atoi(argv[6]) < 0 ? -1 : 1);
        }
        ui_face_tilt_status();
    } else if (!strcmp(argv[1], "look") && argc >= 4) {
        ui_face_look((float)atof(argv[2]), (float)atof(argv[3]));
    } else if (!strcmp(argv[1], "quirk") && argc >= 3) {
        int q = -1;
        for (int i = 1; i < FACE_QUIRK_COUNT; i++) {
            if (!strcmp(argv[2], face_quirk_name((face_quirk_t)i))) q = i;
        }
        if (q < 0) {
            printf("quirks: wink-left wink-right curious-left curious-right hop scan\n");
            r = 1;
        } else {
            ui_face_quirk(q);
        }
    } else {
        int e = face_expr_from_name(argv[1]);
        if (e < 0) {
            printf("unknown expression '%s'\n", argv[1]);
            r = 1;
        } else {
            ui_face_set(e, argc >= 3 ? (uint32_t)atoi(argv[2]) * 1000 : 0);
        }
    }
    bsp_display_unlock();
    return r;
}

// REQ-CAR-19: prueba de orientación en caliente
static void touch_log_cb(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    printf("touch at x=%d y=%d\n", (int)p.x, (int)p.y);
}

static int cmd_display(int argc, char **argv)
{
    display_orient_t o = display_orient_get();
    if (argc < 2) {
        printf("rotation=%d touch=%d/%d/%d\nusage: display rot <0|90|180|270> | "
               "touch <swap> <mx> <my> (-1 = auto) | touchlog\n",
               o.rotation, o.touch_swap, o.touch_mx, o.touch_my);
        return 0;
    }
    if (!strcmp(argv[1], "rot") && argc >= 3) {
        o.rotation = atoi(argv[2]);
    } else if (!strcmp(argv[1], "touch") && argc >= 5) {
        o.touch_swap = atoi(argv[2]);
        o.touch_mx = atoi(argv[3]);
        o.touch_my = atoi(argv[4]);
    } else if (!strcmp(argv[1], "touchlog")) {
        bsp_display_lock((uint32_t)-1);
        lv_obj_add_event_cb(lv_layer_top(), touch_log_cb, LV_EVENT_PRESSED, NULL);
        lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        bsp_display_unlock();
        printf("touch log on (touches are captured by the log until reboot)\n");
        return 0;
    } else {
        printf("bad arguments\n");
        return 1;
    }
    bsp_display_lock((uint32_t)-1);
    esp_err_t err = display_orient_set(&o);
    lv_obj_invalidate(lv_screen_active());
    bsp_display_unlock();
    printf("%s\n", err == ESP_OK ? "ok" : esp_err_to_name(err));
    return err == ESP_OK ? 0 : 1;
}

static int cmd_setup(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "off")) {
        net_setup_stop();
    } else {
        net_setup_start();
    }
    return 0;
}

static int cmd_mem(int argc, char **argv)
{
    printf("internal free=%u min=%u largest=%u | psram free=%u\n",
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return 0;
}

static void print_time(const char *label, int64_t t)
{
    if (t <= 0) {
        printf("%s: -\n", label);
        return;
    }
    char b[32];
    time_t tt = (time_t)t;
    struct tm lt;
    localtime_r(&tt, &lt);
    strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &lt);
    printf("%s: %s\n", label, b);
}

static int cmd_weather(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "fetch")) {
        esp_err_t err = weather_fetch_now();
        printf(err == ESP_OK ? "fetch requested\n" : "too soon: wait 1 min between fetches\n");
        return 0;
    }
    static const char *const WX[] = {"no location", "waiting for network/time", "fetching", "ok", "error"};
    static const char *const AL[] = {"no zone", "no Meteoalarm service", "pending", "ok", "error"};
    weather_status_t st;
    weather_status(&st);
    weather_config_t c = weather_config();
    if (c.has_location) {
        printf("location: %.4f %.4f %s\n", (double)c.lat, (double)c.lon, c.name);
    } else {
        printf("location: none (location <lat> <lon> [name])\n");
    }
    printf("state: %s, last HTTP %d, failures %d%s\n", WX[st.state], st.last_http, st.failures,
           st.stale ? ", data is old" : "");
    print_time("next forecast", st.next_fetch);
    printf("alerts: %s, country '%s' zone '%s', %d active\n", AL[st.alerts], st.country, c.zone, st.alerts_active);
    print_time("next alerts", st.next_alerts);
    static wx_forecast_t f;
    if (weather_get(&f)) {
        print_time("fetched", f.fetched);
        printf("now: %.1f C %s (%s), wind %.1f m/s from %.0f, humidity %.0f%%, rain %.1f mm\n", (double)f.temp,
               f.desc, wx_kind_name((wx_kind_t)f.kind), (double)f.wind, (double)f.wind_dir, (double)f.humidity,
               (double)f.precip1h);
        for (int i = 0; i < f.n_hours; i++) {
            time_t t = (time_t)f.hours[i].t;
            struct tm lt;
            localtime_r(&t, &lt);
            printf("  %02d:00 %5.1f C %-13s %.1f mm\n", lt.tm_hour, (double)f.hours[i].temp,
                   wx_kind_name((wx_kind_t)f.hours[i].kind), (double)f.hours[i].precip);
        }
        for (int d = 0; d < f.n_days; d++) {
            char b[16];
            time_t t = (time_t)(f.days[d].day + 12 * 3600);
            struct tm lt;
            localtime_r(&t, &lt);
            strftime(b, sizeof(b), "%a %d", &lt);
            printf("  %s %5.1f / %5.1f C %-13s %.1f mm\n", b, (double)f.days[d].tmin, (double)f.days[d].tmax,
                   wx_kind_name((wx_kind_t)f.days[d].kind), (double)f.days[d].precip);
        }
    }
    return 0;
}

static int cmd_location(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "clear")) {
        weather_clear_location();
        printf("location cleared\n");
        return 0;
    }
    if (argc < 3) {
        printf("usage: location <lat> <lon> [name...] | location clear\n");
        return 1;
    }
    char name[WEATHER_NAME_MAX];
    join(name, sizeof(name), argc, argv, 3);
    esp_err_t err = weather_set_location(strtof(argv[1], NULL), strtof(argv[2], NULL), name);
    printf(err == ESP_OK ? "location saved\n" : "invalid location\n");
    return err == ESP_OK ? 0 : 1;
}

static int cmd_alerts(int argc, char **argv)
{
    esp_err_t err;
    if (argc >= 2 && !strcmp(argv[1], "off")) {
        err = weather_set_alerts("auto", "");
    } else if (argc >= 3) {
        char zone[WEATHER_ZONE_MAX];
        join(zone, sizeof(zone), argc, argv, 2);
        err = weather_set_alerts(argv[1], zone);
    } else {
        printf("usage: alerts <country|auto> <zone code or name...> | alerts off\n"
               "country: Meteoalarm feed name (spain, portugal, france...); zone: EMMA_ID (ES094) or part of its name\n");
        return 1;
    }
    printf(err == ESP_OK ? "alerts saved\n" : "invalid country or zone\n");
    return err == ESP_OK ? 0 : 1;
}

static int cmd_tile(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: tile <0 status|1 face|2 pomodoro|3 clock|4 weather now|5 weather days>\n");
        return 1;
    }
    ui_request_tile(atoi(argv[1]));
    return 0;
}

// REQ-CLI-13: pantalla activa en RGB565, en base64, entre «SNAP BEGIN w h stride» y «SNAP END»
static int cmd_snap(int argc, char **argv)
{
    lv_draw_buf_t *db = ui_snapshot_take(3000);  // en la tarea de LVGL: dibujar no cabe en la pila de la consola
    if (!db) {
        printf("snapshot failed\n");
        return 1;
    }
    unsigned w = db->header.w, h = db->header.h, stride = db->header.stride;
    printf("SNAP BEGIN %u %u %u\n", w, h, stride);
    const uint8_t *p = db->data;
    size_t total = (size_t)stride * h;
    unsigned char line[80];
    for (size_t o = 0; o < total; o += 57) {
        size_t n = total - o < 57 ? total - o : 57, olen = 0;
        mbedtls_base64_encode(line, sizeof(line), &olen, p + o, n);
        line[olen] = 0;
        printf("%s\n", line);
        if ((o / 57) % 64 == 0) {
            fflush(stdout);
            vTaskDelay(1);  // el volcado dura ~8 s: sin ceder, salta el watchdog de IDLE0 y su log corta la imagen
        }
    }
    printf("SNAP END\n");
    fflush(stdout);
    if (bsp_display_lock(2000) == ESP_OK) {
        lv_draw_buf_destroy(db);
        bsp_display_unlock();
    }
    return 0;
}

// REQ-PRE-11: estado de la presencia y ajustes
static int cmd_presence(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "meter")) {
        mic_meter(!strcmp(argv[2], "on"));
        return 0;
    }
    if (argc >= 4 && !strcmp(argv[1], "set")) {
        bsp_display_lock((uint32_t)-1);
        bool ok = ui_presence_set(argv[2], argv[3]);
        bsp_display_unlock();
        printf(ok ? "saved\n"
                  : "keys: enabled on|off, off_min 1-120, night on|off, night_from HH:MM, night_to HH:MM, "
                    "margin_db 4-30, wake_ms 500-5000, motion_mg 30-500, home_s 0|15-600\n");
        return ok ? 0 : 1;
    }
    if (argc >= 3 && !strcmp(argv[1], "test")) {
        uint32_t a = 0, b = 0;
        if (strcmp(argv[2], "off")) {
            if (argc < 4 || atoi(argv[2]) <= 0 || atoi(argv[3]) <= atoi(argv[2])) {
                printf("usage: presence test <sleepy_s> <off_s> (off_s > sleepy_s) | presence test off\n");
                return 1;
            }
            a = (uint32_t)atoi(argv[2]);
            b = (uint32_t)atoi(argv[3]);
        }
        bsp_display_lock((uint32_t)-1);
        ui_presence_test(a, b);
        bsp_display_unlock();
        printf(a ? "test times: sleepy at %lu s, screen off at %lu s (RAM only)\n" : "normal times\n",
               (unsigned long)a, (unsigned long)b);
        return 0;
    }
    if (argc >= 2) {
        printf("usage: presence [set <key> <value> | test <sleepy_s> <off_s> | test off | meter on|off]\n");
        return 1;
    }
    ui_presence_status_t st;
    ui_presence_status(&st);
    mic_stats_t ms;
    mic_stats(&ms);
    const pres_cfg_t *c = &st.cfg;
    printf("screen: %s (last change: %s), idle %lu s, off after %lu s%s%s\n", st.off ? "off" : "on",
           pres_cause_name(st.cause), (unsigned long)(st.idle_ms / 1000), (unsigned long)(st.off_after_ms / 1000),
           st.test ? " (test)" : "", c->enabled ? "" : ", auto-off disabled");
    printf("night: %s %02d:%02d-%02d:%02d, now %s\n", c->night ? "on" : "off", c->night_from / 60,
           c->night_from % 60, c->night_to / 60, c->night_to % 60, st.night ? "inside" : "outside");
    if (ms.ok) {
        printf("sound: level %.1f dB, floor %.1f dB, trigger %.1f dB, meter %d/%d ms, %u detections\n",
               (double)ms.level_db, (double)ms.floor_db, (double)(ms.floor_db + ms.margin_db), ms.meter_ms,
               ms.wake_ms, ms.detections);
    } else {
        printf("sound: microphones not available\n");
    }
    printf("motion: %s, threshold %d mg, peak since last call %.3f g\n", motion_available() ? "ok" : "missing",
           c->motion_mg, (double)motion_take_peak());
    if (c->home_s) {
        printf("back to face: after %d s without touch; untouched %lu s, %s%s\n", c->home_s,
               (unsigned long)(st.touch_idle_ms / 1000), st.on_face ? "on the face" : "elsewhere",
               st.nav_exempt ? " (exempt)" : "");
    } else {
        printf("back to face: never\n");
    }
    printf("count: %lu off, %lu on, renders %lu\n", (unsigned long)st.offs, (unsigned long)st.wakes,
           (unsigned long)st.renders);
    return 0;
}

static int cmd_pomodoro(int argc, char **argv)
{
    // REQ-POM-19
    int rc = 0;
    bsp_display_lock((uint32_t)-1);
    if (argc >= 4 && !strcmp(argv[1], "set")) {
        if (!ui_pomodoro_set(argv[2], argv[3])) {
            printf("keys: work_min 5-90, short_min 1-30, long_min 5-60, cycle 2-8, sound on|off\n");
            rc = 1;
        } else {
            printf("saved\n");
        }
    } else if (argc >= 3 && !strcmp(argv[1], "test")) {
        if (!strcmp(argv[2], "off")) {
            ui_pomodoro_test(0, 0, 0, 0);
        } else if (argc >= 5 && atoi(argv[2]) > 0 && atoi(argv[3]) > 0 && atoi(argv[4]) > 0) {
            ui_pomodoro_test((uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]), (uint32_t)atoi(argv[4]),
                             argc >= 6 ? atoi(argv[5]) : 0);
        } else {
            printf("usage: pomodoro test <work_s> <short_s> <long_s> [cycle] | pomodoro test off\n");
            rc = 1;
        }
    } else if (argc >= 2 && !ui_pomodoro_command(argv[1])) {
        printf("usage: pomodoro [start|pause|resume|stop|skip | set <key> <value> | test <w> <s> <l> [cycle] | test off]\n");
        rc = 1;
    }
    if (!rc) {
        ui_pomodoro_status();
    }
    bsp_display_unlock();
    return rc;
}

static int cmd_screen(int argc, char **argv)
{
    if (argc < 2 || (strcmp(argv[1], "on") && strcmp(argv[1], "off"))) {
        printf("usage: screen <on|off>\n");
        return 1;
    }
    ui_presence_request_screen(!strcmp(argv[1], "on"));
    return 0;
}

void console_start(void)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    cfg.prompt = "ccxbot>";
    cfg.max_cmdline_length = 256;
    cfg.max_history_len = 8;     // REQ-SIS-38: la consola es solo de pruebas
    cfg.task_stack_size = 3072;
    esp_console_dev_usb_serial_jtag_config_t dev = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    if (esp_console_new_repl_usb_serial_jtag(&dev, &cfg, &repl) != ESP_OK) {
        ESP_LOGW(TAG, "console not available");
        return;
    }
    const esp_console_cmd_t cmds[] = {
        {.command = "notify", .help = "Post a test notification", .func = cmd_notify},
        {.command = "notify-id", .help = "Post a notification with an id (update/expiry test)", .func = cmd_notify_id},
        {.command = "settings", .help = "Show the settings", .func = cmd_settings},
        {.command = "swipe", .help = "Swipe Home <-> Status N times and log fps (AC-SIS-08)", .func = cmd_swipe},
        {.command = "face", .help = "Face: expression, auto, idle, shake, bench (SPEC-004)", .func = cmd_face},
        {.command = "display", .help = "Display orientation test: rot, touch, touchlog (REQ-CAR-19)", .func = cmd_display},
        {.command = "setup", .help = "Open or close the network setup (setup [on|off])", .func = cmd_setup},
        {.command = "mem", .help = "Internal and PSRAM memory", .func = cmd_mem},
        {.command = "weather", .help = "Weather status, or 'weather fetch' (SPEC-006)", .func = cmd_weather},
        {.command = "location", .help = "Weather location: location <lat> <lon> [name] | clear", .func = cmd_location},
        {.command = "alerts", .help = "Weather alerts: alerts <country|auto> <zone> | off", .func = cmd_alerts},
        {.command = "tile", .help = "Show screen N of the row (0..5)", .func = cmd_tile},
        {.command = "presence", .help = "Presence: status | set <key> <value> | test <s> <s> | meter on|off (SPEC-005)", .func = cmd_presence},
        {.command = "pomodoro", .help = "Pomodoro: status | start|pause|resume|stop|skip | set | test (SPEC-007)", .func = cmd_pomodoro},
        {.command = "screen", .help = "Turn the screen on or off (SPEC-005)", .func = cmd_screen},
        {.command = "snap", .help = "Dump the active screen as base64 RGB565", .func = cmd_snap},
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        esp_console_cmd_register(&cmds[i]);
    }
    esp_console_register_help_command();
    esp_console_start_repl(repl);
}
