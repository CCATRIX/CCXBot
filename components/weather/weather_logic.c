// CCXBot · clima: lógica pura (REQ-CLI-01..07, REQ-CLI-09)
#include "weather_logic.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"

// --- símbolos de MET Norway ---

static bool has(const char *s, const char *sub)
{
    return strstr(s, sub) != NULL;
}

wx_kind_t wx_kind_from_symbol(const char *code, bool *night)
{
    if (night) {
        *night = false;
    }
    if (!code || !*code) {
        return WX_UNKNOWN;
    }
    if (night) {
        *night = has(code, "_night");
    }
    if (has(code, "thunder")) return WX_THUNDER;
    if (has(code, "snow")) return WX_SNOW;
    if (has(code, "sleet")) return WX_SLEET;
    if (has(code, "heavyrain")) return WX_HEAVY_RAIN;
    if (has(code, "rain")) return WX_RAIN;
    if (has(code, "fog")) return WX_FOG;
    if (has(code, "partlycloudy") || has(code, "fair")) return WX_PARTLY;
    if (has(code, "cloudy")) return WX_CLOUDY;
    if (has(code, "clearsky")) return WX_CLEAR;
    return WX_UNKNOWN;
}

const char *wx_kind_name(wx_kind_t k)
{
    static const char *const N[WX_KIND_COUNT] = {"Unknown", "Clear",  "Partly cloudy", "Cloudy",       "Fog",
                                                 "Rain",    "Heavy rain", "Sleet",     "Snow",  "Thunderstorm"};
    return (unsigned)k < WX_KIND_COUNT ? N[k] : N[0];
}

void wx_describe(const char *code, char *out, size_t size)
{
    wx_kind_t k = wx_kind_from_symbol(code, NULL);
    const char *base = wx_kind_name(k);
    if (!code) {
        snprintf(out, size, "%s", base);
        return;
    }
    bool light = strncmp(code, "light", 5) == 0 && k != WX_THUNDER;
    bool showers = has(code, "showers") && k != WX_THUNDER;
    if (k == WX_CLEAR && has(code, "_night")) {
        base = "Clear night";
    } else if (k == WX_PARTLY && strncmp(code, "fair", 4) == 0) {
        base = "Fair";
    }
    const char *what = k == WX_SNOW ? "snow" : k == WX_SLEET ? "sleet" : "rain";
    if (showers || light) {
        // «Light rain», «Rain showers», «Light snow showers»
        char w[8];
        snprintf(w, sizeof(w), "%s", what);
        if (!light) w[0] = (char)toupper((unsigned char)w[0]);
        snprintf(out, size, "%s%s%s", light ? "Light " : "", w, showers ? " showers" : "");
    } else {
        snprintf(out, size, "%s", base);
    }
}

// --- fechas ---

int64_t wx_days_from_civil(int y, unsigned m, unsigned d)
{
    // Howard Hinnant, days_from_civil: días desde 1970-01-01
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

static int64_t mk_utc(int y, int mo, int d, int h, int mi, int s)
{
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 60) {
        return -1;
    }
    return wx_days_from_civil(y, (unsigned)mo, (unsigned)d) * 86400 + h * 3600 + mi * 60 + s;
}

int64_t wx_parse_iso8601(const char *s)
{
    int y, mo, d, h, mi, sec = 0, n = 0;
    if (!s || sscanf(s, "%4d-%2d-%2dT%2d:%2d%n", &y, &mo, &d, &h, &mi, &n) != 5) {
        return -1;
    }
    const char *p = s + n;
    if (*p == ':') {
        int k = 0;
        if (sscanf(p, ":%2d%n", &sec, &k) != 1) return -1;
        p += k;
        if (*p == '.') {  // fracciones de segundo
            p++;
            while (isdigit((unsigned char)*p)) p++;
        }
    }
    int64_t t = mk_utc(y, mo, d, h, mi, sec);
    if (t < 0) return -1;
    if (*p == 'Z' || *p == 0) {
        return t;
    }
    int oh, om;
    if ((*p == '+' || *p == '-') && sscanf(p + 1, "%2d:%2d", &oh, &om) == 2) {
        int off = (oh * 3600 + om * 60) * (*p == '+' ? 1 : -1);
        return t - off;
    }
    return -1;
}

static const char *const MONTHS[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *const WDAYS[7] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};  // 1970-01-01 fue jueves

int64_t wx_parse_http_date(const char *s)
{
    char mon[4] = {0};
    int d, y, h, mi, sec;
    if (!s) return -1;
    const char *p = strchr(s, ',');
    p = p ? p + 1 : s;
    if (sscanf(p, " %d %3s %d %d:%d:%d", &d, mon, &y, &h, &mi, &sec) != 6) {
        return -1;
    }
    for (int m = 0; m < 12; m++) {
        if (!strcmp(mon, MONTHS[m])) {
            return mk_utc(y, m + 1, d, h, mi, sec);
        }
    }
    return -1;
}

void wx_format_http_date(int64_t t, char *out, size_t size)
{
    int64_t days = t / 86400, rem = t % 86400;
    if (rem < 0) {
        rem += 86400;
        days--;
    }
    // civil_from_days (Hinnant)
    int64_t z = days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = (int64_t)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += m <= 2;
    int wd = (int)(((days % 7) + 7) % 7);
    snprintf(out, size, "%s, %02u %s %04d %02d:%02d:%02d GMT", WDAYS[wd], d, MONTHS[m - 1], (int)y, (int)(rem / 3600),
             (int)(rem % 3600 / 60), (int)(rem % 60));
}

// --- pronóstico ---

static float num(const cJSON *o, const char *k, float def)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsNumber(v) ? (float)v->valuedouble : def;
}

static const char *symbol(const cJSON *data, const char *period)
{
    const cJSON *p = cJSON_GetObjectItemCaseSensitive(data, period);
    const cJSON *s = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(p, "summary"), "symbol_code");
    return cJSON_IsString(s) ? s->valuestring : NULL;
}

static float precip(const cJSON *data, const char *period)
{
    const cJSON *p = cJSON_GetObjectItemCaseSensitive(data, period);
    return num(cJSON_GetObjectItemCaseSensitive(p, "details"), "precipitation_amount", 0);
}

static int64_t local_midnight(int64_t t)
{
    time_t tt = (time_t)t;
    struct tm lt;
    localtime_r(&tt, &lt);
    lt.tm_hour = 0;
    lt.tm_min = 0;
    lt.tm_sec = 0;
    lt.tm_isdst = -1;
    return (int64_t)mktime(&lt);
}

static int local_hour(int64_t t)
{
    time_t tt = (time_t)t;
    struct tm lt;
    localtime_r(&tt, &lt);
    return lt.tm_hour;
}

bool wx_parse_met(const char *json, size_t len, int64_t now, wx_forecast_t *out)
{
    cJSON *root = cJSON_ParseWithLength(json, len);
    if (!root) {
        return false;
    }
    bool ok = false;
    const cJSON *props = cJSON_GetObjectItemCaseSensitive(root, "properties");
    const cJSON *ts = cJSON_GetObjectItemCaseSensitive(props, "timeseries");
    const cJSON *geom = cJSON_GetObjectItemCaseSensitive(root, "geometry");
    const cJSON *coords = cJSON_GetObjectItemCaseSensitive(geom, "coordinates");
    int n = cJSON_GetArraySize(ts);
    if (!cJSON_IsArray(ts) || n == 0) {
        goto done;
    }
    memset(out, 0, sizeof(*out));
    out->version = WX_CACHE_VERSION;
    if (cJSON_GetArraySize(coords) >= 2) {
        out->lon = (float)cJSON_GetArrayItem(coords, 0)->valuedouble;
        out->lat = (float)cJSON_GetArrayItem(coords, 1)->valuedouble;
    }
    const cJSON *meta = cJSON_GetObjectItemCaseSensitive(props, "meta");
    const cJSON *upd = cJSON_GetObjectItemCaseSensitive(meta, "updated_at");
    out->updated = cJSON_IsString(upd) ? wx_parse_iso8601(upd->valuestring) : 0;
    out->fetched = now;

    // «Ahora»: el último tramo que empieza en o antes de `now` (o el primero si todos son futuros)
    const cJSON *cur = cJSON_GetArrayItem(ts, 0);
    const cJSON *item;
    cJSON_ArrayForEach(item, ts)
    {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(item, "time");
        int64_t tt = cJSON_IsString(t) ? wx_parse_iso8601(t->valuestring) : -1;
        if (tt >= 0 && tt <= now) {
            cur = item;
        }
    }
    {
        const cJSON *data = cJSON_GetObjectItemCaseSensitive(cur, "data");
        const cJSON *det = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(data, "instant"), "details");
        if (!det) {
            goto done;
        }
        out->temp = num(det, "air_temperature", NAN);
        out->wind = num(det, "wind_speed", 0);
        out->wind_dir = num(det, "wind_from_direction", 0);
        out->humidity = num(det, "relative_humidity", 0);
        const char *sym = symbol(data, "next_1_hours");
        if (!sym) sym = symbol(data, "next_6_hours");
        bool night;
        out->kind = (uint8_t)wx_kind_from_symbol(sym, &night);
        out->night = night;
        wx_describe(sym, out->desc, sizeof(out->desc));
        out->precip1h = symbol(data, "next_1_hours") ? precip(data, "next_1_hours") : 0;
        if (isnan(out->temp)) {
            goto done;
        }
    }

    // Próximas horas y días
    const cJSON *cur_tj = cJSON_GetObjectItemCaseSensitive(cur, "time");
    int64_t cur_t = cJSON_IsString(cur_tj) ? wx_parse_iso8601(cur_tj->valuestring) : now;
    // El día 0 es hoy; si el pronóstico empieza más tarde (reloj atrasado), el día de su primer tramo
    int64_t day0 = local_midnight(cur_t > now ? cur_t : now);
    int best_dist[WX_DAYS];
    for (int d = 0; d < WX_DAYS; d++) {
        out->days[d].tmin = 1e9f;
        out->days[d].tmax = -1e9f;
        best_dist[d] = 1 << 30;
    }
    cJSON_ArrayForEach(item, ts)
    {
        const cJSON *tj = cJSON_GetObjectItemCaseSensitive(item, "time");
        if (!cJSON_IsString(tj)) continue;
        int64_t t = wx_parse_iso8601(tj->valuestring);
        const cJSON *data = cJSON_GetObjectItemCaseSensitive(item, "data");
        const cJSON *det = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(data, "instant"), "details");
        float temp = num(det, "air_temperature", NAN);
        if (t < 0 || isnan(temp)) continue;
        const char *s1 = symbol(data, "next_1_hours");
        const char *s6 = symbol(data, "next_6_hours");

        if (t > cur_t && s1 && out->n_hours < WX_HOURS) {
            wx_hour_t *h = &out->hours[out->n_hours++];
            bool night;
            h->t = t;
            h->temp = temp;
            h->kind = (uint8_t)wx_kind_from_symbol(s1, &night);
            h->night = night;
            h->precip = precip(data, "next_1_hours");
        }

        // Día local del tramo (los cambios de hora se resuelven con la medianoche local de cada tramo)
        int64_t mid = local_midnight(t);
        int d = (int)((mid - day0 + 43200) / 86400);  // redondeo: días de 23 o 25 h
        if (d < 0 || d >= WX_DAYS) continue;
        wx_day_t *day = &out->days[d];
        day->day = mid;
        if (temp < day->tmin) day->tmin = temp;
        if (temp > day->tmax) day->tmax = temp;
        // Sin solapar: la próxima hora si la hay; si no, el tramo de 6 h (a partir de ahí los tramos son de 6 h)
        day->precip += s1 ? precip(data, "next_1_hours") : s6 ? precip(data, "next_6_hours") : 0;
        // Símbolo representativo: el del tramo más cercano a las 12:00 locales
        const char *sym = s6 ? s6 : s1;
        if (sym) {
            int dist = abs(local_hour(t) - 12);
            if (dist < best_dist[d]) {
                best_dist[d] = dist;
                day->kind = (uint8_t)wx_kind_from_symbol(sym, NULL);
            }
        }
    }
    for (int d = 0; d < WX_DAYS; d++) {
        if (out->days[d].tmax < -1e8f) break;
        out->n_days = d + 1;
    }
    ok = out->n_days > 0;
done:
    cJSON_Delete(root);
    return ok;
}

// --- planificación, caché y ubicación ---

int64_t wx_next_fetch(int64_t now, bool ok, int64_t expires, int failures)
{
    if (ok) {
        if (expires <= 0) return now + 30 * 60;
        return expires > now + WX_MIN_INTERVAL_S ? expires : now + WX_MIN_INTERVAL_S;
    }
    static const int BACKOFF_MIN[] = {1, 2, 5, 15, 30};
    int i = failures < 1 ? 0 : failures > 5 ? 4 : failures - 1;
    return now + BACKOFF_MIN[i] * 60;
}

bool wx_location_valid(float lat, float lon)
{
    return !isnan(lat) && !isnan(lon) && lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180 &&
           !(lat == 0 && lon == 0);
}

float wx_round4(float v)
{
    return roundf(v * 10000.0f) / 10000.0f;
}

bool wx_cache_valid(const wx_forecast_t *f, float lat, float lon)
{
    // MET devuelve las coordenadas pedidas (a 4 decimales); tolerancia de ~100 m
    return f->version == WX_CACHE_VERSION && f->n_days > 0 && f->n_days <= WX_DAYS && f->n_hours >= 0 &&
           f->n_hours <= WX_HOURS && fabsf(f->lat - lat) < 0.001f && fabsf(f->lon - lon) < 0.001f;
}

// --- países de Meteoalarm (feeds comprobados el 2026-12-07) ---

static const struct {
    const char *tz, *country;
} TZ_COUNTRY[] = {
    {"Europe/Vienna", "austria"},        {"Europe/Brussels", "belgium"},
    {"Europe/Sarajevo", "bosnia-herzegovina"}, {"Europe/Sofia", "bulgaria"},
    {"Europe/Zagreb", "croatia"},        {"Asia/Nicosia", "cyprus"},
    {"Europe/Nicosia", "cyprus"},        {"Asia/Famagusta", "cyprus"},
    {"Europe/Prague", "czechia"},        {"Europe/Copenhagen", "denmark"},
    {"Europe/Tallinn", "estonia"},       {"Europe/Helsinki", "finland"},
    {"Europe/Paris", "france"},          {"Europe/Berlin", "germany"},
    {"Europe/Busingen", "germany"},      {"Europe/Athens", "greece"},
    {"Europe/Budapest", "hungary"},      {"Atlantic/Reykjavik", "iceland"},
    {"Europe/Dublin", "ireland"},        {"Asia/Jerusalem", "israel"},
    {"Asia/Tel_Aviv", "israel"},         {"Europe/Rome", "italy"},
    {"Europe/Riga", "latvia"},           {"Europe/Vilnius", "lithuania"},
    {"Europe/Luxembourg", "luxembourg"}, {"Europe/Malta", "malta"},
    {"Europe/Chisinau", "moldova"},      {"Europe/Podgorica", "montenegro"},
    {"Europe/Amsterdam", "netherlands"}, {"Europe/Oslo", "norway"},
    {"Europe/Warsaw", "poland"},         {"Europe/Lisbon", "portugal"},
    {"Atlantic/Madeira", "portugal"},    {"Atlantic/Azores", "portugal"},
    {"Europe/Skopje", "republic-of-north-macedonia"}, {"Europe/Bucharest", "romania"},
    {"Europe/Belgrade", "serbia"},       {"Europe/Bratislava", "slovakia"},
    {"Europe/Ljubljana", "slovenia"},    {"Europe/Madrid", "spain"},
    {"Africa/Ceuta", "spain"},           {"Atlantic/Canary", "spain"},
    {"Europe/Stockholm", "sweden"},      {"Europe/Zurich", "switzerland"},
    {"Europe/Kiev", "ukraine"},          {"Europe/Kyiv", "ukraine"},
    {"Europe/London", "united-kingdom"}, {"Europe/Belfast", "united-kingdom"},
};

const char *wx_country_from_tz(const char *tz)
{
    if (!tz) return NULL;
    for (size_t i = 0; i < sizeof(TZ_COUNTRY) / sizeof(TZ_COUNTRY[0]); i++) {
        if (!strcmp(tz, TZ_COUNTRY[i].tz)) return TZ_COUNTRY[i].country;
    }
    return NULL;
}

bool wx_country_valid(const char *c)
{
    if (!c) return false;
    for (size_t i = 0; i < sizeof(TZ_COUNTRY) / sizeof(TZ_COUNTRY[0]); i++) {
        if (!strcmp(c, TZ_COUNTRY[i].country)) return true;
    }
    return false;
}

// REQ-CLI-16
wx_temp_band_t wx_temp_band(float temp_c)
{
    long t = lroundf(temp_c);
    return t <= WX_COLD_MAX_C ? WX_TEMP_COLD : t >= WX_HOT_MIN_C ? WX_TEMP_HOT : WX_TEMP_MILD;
}
