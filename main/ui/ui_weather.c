// CCXBot · pantallas del clima: Ahora y Días (REQ-CLI-08..10). Iconos dibujados con primitivas de LVGL (REQ-CLI-09).
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "theme.h"
#include "ui_priv.h"
#include "weather.h"

#define BIG_ICON   104
#define HOUR_ICON  40
#define DAY_ICON   42
#define HOUR_COL_W 54
#define DAY_ROW_H  52

static lv_obj_t *s_now_tile, *s_days_tile;
// Ahora
static lv_obj_t *s_place, *s_big_icon, *s_temp, *s_deg, *s_desc, *s_extra, *s_hours, *s_now_foot, *s_now_msg;
static lv_obj_t *s_hour_lbl[WX_HOURS], *s_hour_icon[WX_HOURS], *s_hour_temp[WX_HOURS];
// Días
static lv_obj_t *s_days_title, *s_days_foot, *s_days_msg;
static lv_obj_t *s_day_row[WX_DAYS], *s_day_name[WX_DAYS], *s_day_icon[WX_DAYS], *s_day_temp[WX_DAYS],
    *s_day_rain[WX_DAYS];

static uint32_t s_ver = UINT32_MAX;
static int s_last_min = -1;

// --- primitivas ---

static lv_obj_t *plain(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *shape(lv_obj_t *box, int x, int y, int w, int h, int radius, lv_color_t c)
{
    lv_obj_t *o = plain(box);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_color(o, c, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

static void circle(lv_obj_t *box, int cx, int cy, int d, lv_color_t c)
{
    shape(box, cx - d / 2, cy - d / 2, d, d, LV_RADIUS_CIRCLE, c);
}

static void sun(lv_obj_t *box, int cx, int cy, int d)
{
    // Disco y halo en anillo
    lv_obj_t *ring = shape(box, cx - d * 8 / 10, cy - d * 8 / 10, d * 16 / 10, d * 16 / 10, LV_RADIUS_CIRCLE, CCX_BG);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(ring, CCX_ACCENT_LIGHT, 0);
    lv_obj_set_style_border_width(ring, LV_MAX(2, d / 10), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_70, 0);
    circle(box, cx, cy, d, CCX_ACCENT);
}

static void moon(lv_obj_t *box, int cx, int cy, int d)
{
    circle(box, cx, cy, d, CCX_ACCENT_LIGHT);  // REQ-CLI-15
    circle(box, cx + d * 3 / 10, cy - d * 2 / 10, d * 85 / 100, CCX_BG);  // creciente por recorte
}

// Nube en el rectángulo (x, y, w); alto ≈ 0,55 w
static void cloud(lv_obj_t *box, int x, int y, int w, lv_color_t c)
{
    int h = w * 55 / 100;
    circle(box, x + w * 30 / 100, y + h * 50 / 100, w * 40 / 100, c);
    circle(box, x + w * 58 / 100, y + h * 38 / 100, w * 52 / 100, c);
    circle(box, x + w * 80 / 100, y + h * 62 / 100, w * 32 / 100, c);
    shape(box, x + w * 8 / 100, y + h * 50 / 100, w * 84 / 100, h * 50 / 100, LV_RADIUS_CIRCLE, c);
}

static void drops(lv_obj_t *box, int s, int n, lv_color_t c, bool dots)
{
    int y = s * 72 / 100, w = LV_MAX(3, s / 14), h = dots ? w : s / 5;
    for (int i = 0; i < n; i++) {
        int x = s * (22 + i * (60 / (n > 1 ? n - 1 : 1))) / 100;
        int yy = y + ((i & 1) ? s / 14 : 0);
        if (dots) {
            circle(box, x, yy + w, w * 2, c);
        } else {
            shape(box, x - w / 2, yy, w, h, w / 2, c);
        }
    }
}

static void bolt(lv_obj_t *box, int s)
{
    int w = LV_MAX(3, s / 12);
    lv_obj_t *a = shape(box, s * 52 / 100, s * 60 / 100, w, s * 22 / 100, 1, CCX_ACCENT);
    lv_obj_set_style_transform_rotation(a, 250, 0);
    lv_obj_t *b = shape(box, s * 42 / 100, s * 76 / 100, w, s * 22 / 100, 1, CCX_ACCENT);
    lv_obj_set_style_transform_rotation(b, 250, 0);
    shape(box, s * 42 / 100, s * 76 / 100, s * 16 / 100, w, 1, CCX_ACCENT);
}

static void icon_draw(lv_obj_t *box, wx_kind_t k, bool night)
{
    lv_obj_clean(box);
    int s = lv_obj_get_width(box);
    switch (k) {
    case WX_CLEAR:
        if (night) {
            moon(box, s / 2, s / 2, s * 60 / 100);
        } else {
            sun(box, s / 2, s / 2, s * 48 / 100);
        }
        return;
    case WX_PARTLY:
        if (night) {
            moon(box, s * 36 / 100, s * 34 / 100, s * 42 / 100);
        } else {
            sun(box, s * 36 / 100, s * 34 / 100, s * 34 / 100);
        }
        cloud(box, s * 22 / 100, s * 40 / 100, s * 74 / 100, CCX_TEXT_2);
        return;
    case WX_CLOUDY:
        cloud(box, s * 6 / 100, s * 24 / 100, s * 88 / 100, CCX_TEXT_2);
        return;
    case WX_FOG:
        for (int i = 0; i < 4; i++) {
            int inset = (i & 1) ? s / 8 : 0;
            shape(box, s / 10 + inset, s * (26 + i * 16) / 100, s * 80 / 100 - inset, LV_MAX(3, s / 14),
                  LV_RADIUS_CIRCLE, CCX_TEXT_MUTED);
        }
        return;
    case WX_UNKNOWN:
    default: {
        lv_obj_t *q = ui_label(box, s > 60 ? &ccx_font_title : &ccx_font_body, CCX_TEXT_MUTED, "?");
        lv_obj_center(q);
        return;
    }
    }
}

static void icon_draw_wet(lv_obj_t *box, wx_kind_t k)
{
    lv_obj_clean(box);
    int s = lv_obj_get_width(box);
    cloud(box, s * 8 / 100, s * 12 / 100, s * 84 / 100, k == WX_THUNDER || k == WX_HEAVY_RAIN ? CCX_TEXT_MUTED : CCX_TEXT_2);
    switch (k) {
    // REQ-CLI-15: lluvia en cielo, nieve en hielo
    case WX_RAIN: drops(box, s, 3, CCX_SKY, false); break;
    case WX_HEAVY_RAIN: drops(box, s, 5, CCX_SKY, false); break;
    case WX_SLEET:
        drops(box, s, 2, CCX_SKY, false);
        circle(box, s / 2, s * 82 / 100, LV_MAX(5, s / 8), CCX_ICE);
        break;
    case WX_SNOW: drops(box, s, 3, CCX_ICE, true); break;
    case WX_THUNDER: bolt(box, s); break;
    default: break;
    }
}

static void icon_set(lv_obj_t *box, uint8_t kind, bool night)
{
    wx_kind_t k = (wx_kind_t)kind;
    if (k == WX_RAIN || k == WX_HEAVY_RAIN || k == WX_SLEET || k == WX_SNOW || k == WX_THUNDER) {
        icon_draw_wet(box, k);
    } else {
        icon_draw(box, k, night);
    }
}

static lv_obj_t *icon_box(lv_obj_t *parent, int size)
{
    lv_obj_t *b = plain(parent);
    lv_obj_set_size(b, size, size);
    return b;
}

// --- textos ---

static void fmt_temp(char *out, size_t n, float t)
{
    int v = (int)lroundf(t);
    snprintf(out, n, "%d", v == 0 ? 0 : v);  // sin «-0»
}

static void footer_text(char *out, size_t n, const weather_status_t *st, const wx_forecast_t *f)
{
    char when[8] = "--:--";
    if (st->has_data) {
        ui_format_time(when, sizeof(when), f->fetched, "%H:%M");
    }
    char al[32];
    switch (st->alerts) {
    case ALERTS_NO_ZONE: snprintf(al, sizeof(al), "Set alert zone"); break;
    case ALERTS_NO_SERVICE: snprintf(al, sizeof(al), "No alerts service"); break;
    case ALERTS_PENDING: snprintf(al, sizeof(al), "Alerts..."); break;
    case ALERTS_ERROR: snprintf(al, sizeof(al), "Alerts offline"); break;
    case ALERTS_OK:
    default:
        if (st->alerts_active == 0) {
            snprintf(al, sizeof(al), "No alerts");
        } else {
            snprintf(al, sizeof(al), "%d alert%s", st->alerts_active, st->alerts_active > 1 ? "s" : "");
        }
        break;
    }
    // REQ-CLI-08: atribución de MET Norway (CC BY 4.0), hora del dato y estado de los avisos
    snprintf(out, n, "%sMET Norway %s\n%s", st->stale ? "Old data - " : "", when, al);
}

static const char *empty_message(const weather_status_t *st)
{
    switch (st->state) {
    case WEATHER_NO_LOCATION: return "Set location\n\nconsole: location <lat> <lon>";
    case WEATHER_WAITING: return "Waiting for WiFi...";
    case WEATHER_FETCHING: return "Loading...";
    case WEATHER_ERROR: return "Weather unavailable";
    default: return "";
    }
}

// --- creación ---

static lv_obj_t *centered_msg(lv_obj_t *tile)
{
    lv_obj_t *m = ui_label(tile, &ccx_font_body, CCX_TEXT_2, "");
    lv_obj_set_width(m, 320);
    lv_obj_set_style_text_align(m, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(m);
    return m;
}

static lv_obj_t *footer(lv_obj_t *tile)
{
    lv_obj_t *f = ui_label(tile, &ccx_font_small, CCX_TEXT_MUTED, "");
    lv_obj_set_style_text_align(f, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(f, LV_ALIGN_BOTTOM_MID, 0, -34);
    return f;
}

static void create_now(lv_obj_t *tile)
{
    s_place = ui_label(tile, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align(s_place, LV_ALIGN_TOP_MID, 0, 44);

    // Icono grande y temperatura, centrados juntos
    lv_obj_t *row = plain(tile);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, 14, 0);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 76);
    s_big_icon = icon_box(row, BIG_ICON);
    s_temp = ui_label(row, &ccx_font_clock, CCX_TEXT, "");
    s_deg = ui_label(row, &ccx_font_title, CCX_TEXT_2, "\xC2\xB0" "C");
    lv_obj_set_style_pad_top(s_deg, 14, 0);

    s_desc = ui_label(tile, &ccx_font_body, CCX_TEXT, "");
    lv_obj_align(s_desc, LV_ALIGN_TOP_MID, 0, 196);
    s_extra = ui_label(tile, &ccx_font_small, CCX_TEXT_2, "");
    lv_obj_align(s_extra, LV_ALIGN_TOP_MID, 0, 228);

    // Próximas horas
    s_hours = plain(tile);
    lv_obj_set_size(s_hours, HOUR_COL_W * WX_HOURS, 96);
    lv_obj_align(s_hours, LV_ALIGN_TOP_MID, 0, 268);
    for (int i = 0; i < WX_HOURS; i++) {
        int x = i * HOUR_COL_W;
        s_hour_lbl[i] = ui_label(s_hours, &ccx_font_small, CCX_TEXT_MUTED, "");
        lv_obj_set_width(s_hour_lbl[i], HOUR_COL_W);
        lv_obj_set_style_text_align(s_hour_lbl[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(s_hour_lbl[i], x, 0);
        s_hour_icon[i] = icon_box(s_hours, HOUR_ICON);
        lv_obj_set_pos(s_hour_icon[i], x + (HOUR_COL_W - HOUR_ICON) / 2, 24);
        s_hour_temp[i] = ui_label(s_hours, &ccx_font_small, CCX_TEXT, "");
        lv_obj_set_width(s_hour_temp[i], HOUR_COL_W);
        lv_obj_set_style_text_align(s_hour_temp[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(s_hour_temp[i], x, 68);
    }
    s_now_foot = footer(tile);
    s_now_msg = centered_msg(tile);
}

static void create_days(lv_obj_t *tile)
{
    s_days_title = ui_label(tile, &ccx_font_title, CCX_ACCENT, "Next days");
    lv_obj_align(s_days_title, LV_ALIGN_TOP_MID, 0, 44);
    for (int d = 0; d < WX_DAYS; d++) {
        lv_obj_t *r = plain(tile);
        s_day_row[d] = r;
        lv_obj_set_size(r, 330, DAY_ROW_H);
        lv_obj_align(r, LV_ALIGN_TOP_MID, 0, 96 + d * DAY_ROW_H);
        s_day_name[d] = ui_label(r, &ccx_font_body, CCX_TEXT, "");
        lv_obj_align(s_day_name[d], LV_ALIGN_LEFT_MID, 0, 0);
        s_day_icon[d] = icon_box(r, DAY_ICON);
        lv_obj_align(s_day_icon[d], LV_ALIGN_LEFT_MID, 70, 0);
        s_day_temp[d] = ui_label(r, &ccx_font_body, CCX_TEXT, "");
        lv_obj_align(s_day_temp[d], LV_ALIGN_LEFT_MID, 124, 0);
        s_day_rain[d] = ui_label(r, &ccx_font_small, CCX_TEXT_2, "");
        lv_obj_align(s_day_rain[d], LV_ALIGN_RIGHT_MID, 0, 0);
    }
    s_days_foot = footer(tile);
    s_days_msg = centered_msg(tile);
}

void ui_weather_create(lv_obj_t *now_tile, lv_obj_t *days_tile)
{
    s_now_tile = now_tile;
    s_days_tile = days_tile;
    create_now(now_tile);
    create_days(days_tile);
    ui_weather_tick();
}

// --- actualización ---

static void show(lv_obj_t *o, bool v)
{
    if (v) {
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}

static void refresh(void)
{
    static wx_forecast_t f;  // ~400 B: fuera de la pila de LVGL
    weather_status_t st;
    weather_status(&st);
    bool has = weather_get(&f);
    ui_home_weather(has, f.temp, f.humidity, st.stale);  // REQ-CLI-14
    weather_config_t cfg = weather_config();
    char buf[96], t[8];

    // Ahora
    show(s_now_msg, !has);
    lv_label_set_text(s_now_msg, empty_message(&st));
    lv_obj_t *now_parts[] = {s_place, lv_obj_get_parent(s_big_icon), s_desc, s_extra, s_hours};
    for (size_t i = 0; i < sizeof(now_parts) / sizeof(now_parts[0]); i++) show(now_parts[i], has);
    footer_text(buf, sizeof(buf), &st, &f);
    lv_label_set_text(s_now_foot, has || st.state != WEATHER_NO_LOCATION ? buf : "");
    lv_label_set_text(s_days_foot, has || st.state != WEATHER_NO_LOCATION ? buf : "");
    lv_obj_set_style_text_color(s_now_foot, st.stale ? CCX_WARN : CCX_TEXT_MUTED, 0);
    lv_obj_set_style_text_color(s_days_foot, st.stale ? CCX_WARN : CCX_TEXT_MUTED, 0);

    if (has) {
        lv_label_set_text(s_place, cfg.name[0] ? cfg.name : "Now");
        icon_set(s_big_icon, f.kind, f.night);
        fmt_temp(t, sizeof(t), f.temp);
        lv_label_set_text(s_temp, t);
        wx_temp_band_t band = wx_temp_band(f.temp);  // REQ-CLI-16
        lv_obj_set_style_text_color(s_temp, band == WX_TEMP_COLD ? CCX_SKY : band == WX_TEMP_HOT ? CCX_ACCENT : CCX_TEXT,
                                    0);
        lv_label_set_text(s_desc, f.desc);
        char hi[8] = "", lo[8] = "";
        if (f.n_days > 0) {
            fmt_temp(hi, sizeof(hi), f.days[0].tmax);
            fmt_temp(lo, sizeof(lo), f.days[0].tmin);
        }
        snprintf(buf, sizeof(buf), "H %s\xC2\xB0  L %s\xC2\xB0   %d km/h   %d%%", hi, lo, (int)lroundf(f.wind * 3.6f),
                 (int)lroundf(f.humidity));
        lv_label_set_text(s_extra, buf);
        for (int i = 0; i < WX_HOURS; i++) {
            bool v = i < f.n_hours;
            show(s_hour_lbl[i], v);
            show(s_hour_icon[i], v);
            show(s_hour_temp[i], v);
            if (!v) continue;
            ui_format_time(t, sizeof(t), f.hours[i].t, "%H");
            lv_label_set_text(s_hour_lbl[i], t);
            icon_set(s_hour_icon[i], f.hours[i].kind, f.hours[i].night);
            fmt_temp(t, sizeof(t), f.hours[i].temp);
            lv_label_set_text_fmt(s_hour_temp[i], "%s\xC2\xB0", t);
        }
    }

    // Días
    show(s_days_msg, !has);
    lv_label_set_text(s_days_msg, empty_message(&st));
    show(s_days_title, has);
    for (int d = 0; d < WX_DAYS; d++) {
        bool v = has && d < f.n_days;
        show(s_day_row[d], v);
        if (!v) continue;
        if (d == 0) {
            lv_label_set_text(s_day_name[d], "Today");
        } else {
            ui_format_time(t, sizeof(t), f.days[d].day + 12 * 3600, "%a");
            lv_label_set_text(s_day_name[d], t);
        }
        icon_set(s_day_icon[d], f.days[d].kind, false);
        char lo[8], hi[8];
        fmt_temp(lo, sizeof(lo), f.days[d].tmin);
        fmt_temp(hi, sizeof(hi), f.days[d].tmax);
        lv_label_set_text_fmt(s_day_temp[d], "%s\xC2\xB0 / %s\xC2\xB0", lo, hi);
        if (f.days[d].precip >= 0.5f) {
            lv_label_set_text_fmt(s_day_rain[d], "%d mm", (int)lroundf(f.days[d].precip));
        } else {
            lv_label_set_text(s_day_rain[d], "");
        }
    }
}

void ui_weather_tick(void)
{
    // Redibuja con cada dato nuevo y una vez por minuto (dato antiguo, horas)
    time_t now = time(NULL);
    int min = (int)(now / 60);
    uint32_t v = weather_version();
    if (v == s_ver && min == s_last_min) {
        return;
    }
    s_ver = v;
    s_last_min = min;
    refresh();
}
