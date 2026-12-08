// REQ-CLI-01..07, REQ-CLI-09 (AC-CLI-01)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "alerts_logic.h"
#include "check.h"
#include "weather_logic.h"

static char *load(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    *len = fread(b, 1, (size_t)n, f);
    b[*len] = 0;
    fclose(f);
    return b;
}

static void test_symbols(void)
{
    bool night;
    CHECK(wx_kind_from_symbol("clearsky_night", &night) == WX_CLEAR && night);
    CHECK(wx_kind_from_symbol("clearsky_day", &night) == WX_CLEAR && !night);
    CHECK(wx_kind_from_symbol("fair_polartwilight", &night) == WX_PARTLY && !night);
    CHECK(wx_kind_from_symbol("partlycloudy_day", NULL) == WX_PARTLY);
    CHECK(wx_kind_from_symbol("cloudy", NULL) == WX_CLOUDY);
    CHECK(wx_kind_from_symbol("fog", NULL) == WX_FOG);
    CHECK(wx_kind_from_symbol("lightrainshowers_day", NULL) == WX_RAIN);
    CHECK(wx_kind_from_symbol("heavyrain", NULL) == WX_HEAVY_RAIN);
    CHECK(wx_kind_from_symbol("heavyrainandthunder", NULL) == WX_THUNDER);
    CHECK(wx_kind_from_symbol("lightssleetshowersandthunder_day", NULL) == WX_THUNDER);
    CHECK(wx_kind_from_symbol("sleet", NULL) == WX_SLEET);
    CHECK(wx_kind_from_symbol("heavysnowshowers_night", NULL) == WX_SNOW);
    CHECK(wx_kind_from_symbol("", NULL) == WX_UNKNOWN && wx_kind_from_symbol(NULL, NULL) == WX_UNKNOWN);
    CHECK(wx_kind_from_symbol("something_new", NULL) == WX_UNKNOWN);

    char d[WX_DESC_MAX];
    wx_describe("lightrain", d, sizeof(d));
    CHECK(!strcmp(d, "Light rain"));
    wx_describe("rainshowers_day", d, sizeof(d));
    CHECK(!strcmp(d, "Rain showers"));
    wx_describe("lightsnowshowers_night", d, sizeof(d));
    CHECK(!strcmp(d, "Light snow showers"));
    wx_describe("clearsky_night", d, sizeof(d));
    CHECK(!strcmp(d, "Clear night"));
    wx_describe("fair_day", d, sizeof(d));
    CHECK(!strcmp(d, "Fair"));
    wx_describe("heavyrainandthunder", d, sizeof(d));
    CHECK(!strcmp(d, "Thunderstorm"));
}

static void test_dates(void)
{
    CHECK(wx_parse_iso8601("1970-01-01T00:00:00Z") == 0);
    CHECK(wx_parse_iso8601("2026-12-07T01:00:00Z") == 1796605200);
    CHECK(wx_parse_iso8601("2026-12-07T02:00:00+01:00") == 1796605200);
    CHECK(wx_parse_iso8601("2026-12-07T08:59:59+00:00") == 1796605200 + 7 * 3600 + 59 * 60 + 59);
    CHECK(wx_parse_iso8601("2026-12-06T23:18:06.123Z") > 0);
    CHECK(wx_parse_iso8601("garbage") == -1 && wx_parse_iso8601(NULL) == -1);
    int64_t t = wx_parse_http_date("Mon, 07 Dec 2026 01:35:29 GMT");
    CHECK(t == 1796605200 + 35 * 60 + 29);
    char s[40];
    wx_format_http_date(t, s, sizeof(s));
    CHECK(!strcmp(s, "Mon, 07 Dec 2026 01:35:29 GMT"));
    wx_format_http_date(951782400, s, sizeof(s));  // 2000-02-29
    CHECK(!strcmp(s, "Tue, 29 Feb 2000 00:00:00 GMT"));
    CHECK(wx_parse_http_date("nope") == -1);
}

static void test_forecast(void)
{
    size_t len;
    char *json = load("fixtures/met_compact.json", &len);
    CHECK(json != NULL);
    if (!json) return;
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);  // Europe/Madrid
    tzset();
    int64_t now = wx_parse_iso8601("2026-12-07T01:20:00Z");
    wx_forecast_t f;
    CHECK(wx_parse_met(json, len, now, &f));
    CHECK(fabsf(f.temp - 4.9f) < 0.01f);
    CHECK(f.kind == WX_CLEAR && f.night);
    CHECK(!strcmp(f.desc, "Clear night"));
    CHECK(fabsf(f.lat - 40.42f) < 0.001f && fabsf(f.lon + 3.70f) < 0.001f);
    CHECK(f.updated == wx_parse_iso8601("2026-12-06T23:18:06Z"));
    CHECK(f.fetched == now);
    // 6 horas siguientes, una por hora, después de «ahora»
    CHECK(f.n_hours == WX_HOURS);
    CHECK(f.hours[0].t == wx_parse_iso8601("2026-12-07T02:00:00Z"));
    for (int i = 1; i < f.n_hours; i++) CHECK(f.hours[i].t - f.hours[i - 1].t == 3600);
    // 5 días locales consecutivos, con mínima ≤ máxima
    CHECK(f.n_days == WX_DAYS);
    CHECK(f.days[0].day == wx_parse_iso8601("2026-12-06T23:00:00Z"));  // medianoche en Madrid (UTC+1)
    for (int d = 0; d < f.n_days; d++) {
        CHECK(f.days[d].tmin <= f.days[d].tmax);
        CHECK(f.days[d].precip >= 0);
        CHECK(f.days[d].kind != WX_UNKNOWN);
        if (d) CHECK(f.days[d].day - f.days[d - 1].day == 86400);
    }
    // «Ahora» sin tramo pasado: el primero
    wx_forecast_t g;
    CHECK(wx_parse_met(json, len, now - 86400, &g) && fabsf(g.temp - 4.9f) < 0.01f);
    // JSON que no es un pronóstico
    CHECK(!wx_parse_met("{}", 2, now, &g));
    CHECK(!wx_parse_met("not json", 8, now, &g));
    CHECK(!wx_parse_met(json, len / 2, now, &g));  // cortado

    // Caché
    CHECK(wx_cache_valid(&f, 40.42f, -3.70f));
    CHECK(!wx_cache_valid(&f, 41.0f, -3.70f));
    f.version = 99;
    CHECK(!wx_cache_valid(&f, 40.42f, -3.70f));
    free(json);
}

static void test_sched_and_settings(void)
{
    int64_t now = 1000000;
    CHECK(wx_next_fetch(now, true, now + 3600, 0) == now + 3600);
    CHECK(wx_next_fetch(now, true, now + 60, 0) == now + WX_MIN_INTERVAL_S);  // nunca antes de 10 min
    CHECK(wx_next_fetch(now, true, 0, 0) == now + 1800);
    CHECK(wx_next_fetch(now, false, 0, 1) == now + 60);
    CHECK(wx_next_fetch(now, false, 0, 3) == now + 300);
    CHECK(wx_next_fetch(now, false, 0, 9) == now + 1800);

    CHECK(wx_location_valid(40.42f, -3.70f) && wx_location_valid(-90, 180));
    CHECK(!wx_location_valid(91, 0) && !wx_location_valid(0, -181) && !wx_location_valid(0, 0) &&
          !wx_location_valid(NAN, 1));
    CHECK(fabsf(wx_round4(40.416775f) - 40.4168f) < 0.00001f);

    CHECK(!strcmp(wx_country_from_tz("Europe/Madrid"), "spain"));
    CHECK(!strcmp(wx_country_from_tz("Atlantic/Canary"), "spain"));
    CHECK(!strcmp(wx_country_from_tz("Europe/London"), "united-kingdom"));
    CHECK(wx_country_from_tz("America/New_York") == NULL && wx_country_from_tz(NULL) == NULL);
    CHECK(wx_country_valid("germany") && !wx_country_valid("atlantis"));
}

static int run_alerts(const char *xml, size_t len, size_t chunk, size_t cap, const char *zone, int64_t now,
                      wx_alerts_parser_t *p, bool *fit)
{
    char *buf = malloc(cap);
    wx_alerts_begin(p, buf, cap, zone, now);
    *fit = true;
    for (size_t o = 0; o < len; o += chunk) {
        size_t k = len - o < chunk ? len - o : chunk;
        if (!wx_alerts_feed(p, xml + o, k)) *fit = false;
    }
    free(buf);
    return p->n;
}

static void test_alerts(void)
{
    size_t len;
    char *xml = load("fixtures/meteoalarm_spain.xml", &len);
    CHECK(xml != NULL);
    if (!xml) return;
    int64_t now = wx_parse_iso8601("2026-12-07T01:20:00Z");
    static wx_alerts_parser_t p, q;
    bool fit;

    // Zona por código: los avisos en vigor de ES094, sin los caducados ni repetidos
    int n = run_alerts(xml, len, 4096, 16384, "ES094", now, &p, &fit);
    CHECK(fit && p.entries == 33);
    // Dos emisiones en vigor del mismo aviso (17:58 y 20:54): queda solo la más reciente
    CHECK(n == 1);
    if (n == 1) {
        CHECK(strstr(p.alerts[0].id, "PRP1070990448") != NULL);
        CHECK(p.alerts[0].sent == wx_parse_iso8601("2026-12-06T20:54:08Z"));
    }
    for (int i = 0; i < n; i++) {
        CHECK(!strcmp(p.alerts[i].code, "ES094"));
        CHECK(!strcmp(p.alerts[i].area, "Sol y Guadalhorce"));
        CHECK(p.alerts[i].expires > now);
        CHECK(!strcmp(p.alerts[i].title, "Yellow Rain Warning"));
        CHECK(wx_alert_prio(p.alerts[i].severity) == 0);
        CHECK(p.alerts[i].id[0] && p.alerts[i].onset > 0);
    }
    // El mismo resultado troceando de cualquier manera (streaming)
    static const size_t CH[] = {1, 7, 63, 500, 1023, 100000};
    for (size_t i = 0; i < sizeof(CH) / sizeof(CH[0]); i++) {
        int m = run_alerts(xml, len, CH[i], 16384, "ES094", now, &q, &fit);
        CHECK(m == n && q.entries == 33 && fit);
        if (m == n && n) CHECK(!strcmp(q.alerts[0].id, p.alerts[0].id));
    }
    // Zona por nombre, sin mayúsculas ni tildes de por medio
    CHECK(run_alerts(xml, len, 4096, 16384, "guadalhorce", now, &q, &fit) == n);
    // Con caracteres no ASCII en el nombre
    CHECK(run_alerts(xml, len, 4096, 16384, "Alagón", wx_parse_iso8601("2026-12-06T00:00:00Z"), &q, &fit) >= 1);
    // Sin zona o zona inexistente: nada
    CHECK(run_alerts(xml, len, 4096, 16384, "", now, &q, &fit) == 0);
    CHECK(run_alerts(xml, len, 4096, 16384, "Atlantis", now, &q, &fit) == 0 && q.entries == 33);
    // Todo caducado
    CHECK(run_alerts(xml, len, 4096, 16384, "ES094", now + 30 * 86400, &q, &fit) == 0);
    // Búfer demasiado pequeño: avisa y no se rompe
    run_alerts(xml, len, 300, 256, "ES094", now, &q, &fit);
    CHECK(!fit && q.n == 0);

    CHECK(wx_alert_prio("Moderate") == 0 && wx_alert_prio("Minor") == 0 && wx_alert_prio("Severe") == 1 &&
          wx_alert_prio("Extreme") == 2 && wx_alert_prio(NULL) == 0);
    CHECK(wx_alert_zone_match("es094", "ES094", "x") && !wx_alert_zone_match("ES09", "ES094", "x"));
    free(xml);
}

// REQ-CLI-16 (AC-CLI-09)
static void test_temp_band(void)
{
    CHECK(wx_temp_band(9.0f) == WX_TEMP_COLD && wx_temp_band(9.4f) == WX_TEMP_COLD);
    CHECK(wx_temp_band(9.5f) == WX_TEMP_MILD && wx_temp_band(10.0f) == WX_TEMP_MILD);
    CHECK(wx_temp_band(24.0f) == WX_TEMP_MILD && wx_temp_band(24.4f) == WX_TEMP_MILD);
    CHECK(wx_temp_band(24.5f) == WX_TEMP_HOT && wx_temp_band(25.0f) == WX_TEMP_HOT && wx_temp_band(41.0f) == WX_TEMP_HOT);
    CHECK(wx_temp_band(0.0f) == WX_TEMP_COLD && wx_temp_band(-0.4f) == WX_TEMP_COLD && wx_temp_band(-12.6f) == WX_TEMP_COLD);
    CHECK(wx_temp_band(7.9f) == WX_TEMP_COLD);
}

void test_weather(void)
{
    printf("weather\n");
    test_symbols();
    test_dates();
    test_forecast();
    test_sched_and_settings();
    test_alerts();
    test_temp_band();
}
