// CCXBot · hora: zona horaria, SNTP y RTC (REQ-SIS-21..25)
#include "clock.h"

#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "pcf85063.h"
#include "settings.h"

// Respaldo mundial e independiente del pool (REQ-SIS-21).
#define NTP_FALLBACK        "time.cloudflare.com"
#define SNTP_RESYNC_MS      (6 * 3600 * 1000)  // REQ-SIS-21: cada 6 h

static const char *TAG = "clock";
static clock_status_t s_status;
static bool s_rtc_ok;
static bool s_sntp_started;
static char s_ntp_primary[SETTINGS_NTP_MAX];

// UTC (struct tm) → segundos UNIX, sin depender de la zona horaria. newlib no trae timegm.
// Algoritmo «days from civil» de Howard Hinnant (dominio público).
static time_t utc_to_time(const struct tm *t)
{
    int y = t->tm_year + 1900;
    int m = t->tm_mon + 1;
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + t->tm_mday - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + doe - 719468;
    return (time_t)(days * 86400 + t->tm_hour * 3600 + t->tm_min * 60 + t->tm_sec);
}

void clock_apply_tz(const char *posix)
{
    setenv("TZ", posix, 1);
    tzset();
}

bool clock_valid(void)
{
    // REQ-SIS-23: una hora anterior a la compilación no es válida.
    return time(NULL) >= (time_t)CCX_BUILD_EPOCH;
}

clock_status_t clock_status(void)
{
    return s_status;
}

const char *clock_source_str(clock_source_t s)
{
    switch (s) {
    case CLOCK_SOURCE_RTC: return "RTC";
    case CLOCK_SOURCE_NTP: return "NTP";
    default: return "none";
    }
}

static void on_sync(struct timeval *tv)
{
    s_status.source = CLOCK_SOURCE_NTP;
    s_status.last_sync = tv->tv_sec;
    // REQ-SIS-22: la hora NTP se guarda en el RTC en UTC.
    if (s_rtc_ok) {
        struct tm utc;
        gmtime_r(&tv->tv_sec, &utc);
        esp_err_t err = pcf85063_write_utc(&utc);
        ESP_LOGI(TAG, "time synced by NTP, RTC %s", err == ESP_OK ? "updated" : "write FAILED");
    } else {
        ESP_LOGI(TAG, "time synced by NTP");
    }
}

esp_err_t clock_init(i2c_master_bus_handle_t bus, uint8_t rtc_addr)
{
    settings_t s = settings_get();
    clock_apply_tz(s.tz_posix);  // REQ-SIS-25

    s_rtc_ok = pcf85063_init(bus, rtc_addr) == ESP_OK;
    if (!s_rtc_ok) {
        ESP_LOGW(TAG, "RTC not available");
        return ESP_OK;
    }
    struct tm utc;
    bool valid = false;
    if (pcf85063_read_utc(&utc, &valid) == ESP_OK && valid) {
        // REQ-SIS-23: el RTC guarda UTC; mktime trabajaría en hora local.
        time_t t = utc_to_time(&utc);
        if (t >= (time_t)CCX_BUILD_EPOCH) {
            struct timeval tv = {.tv_sec = t};
            settimeofday(&tv, NULL);
            s_status.source = CLOCK_SOURCE_RTC;
            ESP_LOGI(TAG, "time from RTC");
            return ESP_OK;
        }
    }
    ESP_LOGW(TAG, "RTC time not valid (power lost or never set)");
    return ESP_OK;
}

void clock_start_sntp(void)
{
    if (s_sntp_started) {
        return;
    }
    s_sntp_started = true;
    settings_t s = settings_get();
    strcpy(s_ntp_primary, s.ntp_server);  // esp_sntp guarda el puntero: la cadena debe vivir siempre
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(2, ESP_SNTP_SERVER_LIST(s_ntp_primary, NTP_FALLBACK));
    cfg.sync_cb = on_sync;
    cfg.start = true;  // empieza en cuanto haya IP y reintenta solo
    esp_netif_sntp_init(&cfg);
    sntp_set_sync_interval(SNTP_RESYNC_MS);
    ESP_LOGI(TAG, "SNTP started (%s, %s)", s_ntp_primary, NTP_FALLBACK);
}
