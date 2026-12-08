// REQ-SIS-04..06
#include "check.h"
#include "settings_logic.h"

void test_settings(void)
{
    printf("settings\n");
    settings_t s;
    settings_defaults(&s);
    CHECK(s.brightness == 80);
    CHECK(s.volume == 40);
    CHECK_STR(s.tz_name, "Europe/Madrid");
    CHECK_STR(s.tz_posix, "CET-1CEST,M3.5.0,M10.5.0/3");
    CHECK_STR(s.ntp_server, "pool.ntp.org");
    CHECK(settings_sanitize(&s) == 0);

    CHECK(!settings_brightness_valid(9) && settings_brightness_valid(10) && settings_brightness_valid(100));
    CHECK(!settings_brightness_valid(101));
    CHECK(settings_volume_valid(0) && settings_volume_valid(100) && !settings_volume_valid(-1));

    // AC-SIS-12: valores corruptos o fuera de rango vuelven al valor por defecto
    settings_t bad;
    memset(&bad, 0x7f, sizeof(bad));  // basura, sin terminadores
    bad.brightness = 500;
    bad.volume = -3;
    CHECK(settings_sanitize(&bad) == 4);
    CHECK(bad.brightness == 80 && bad.volume == 40);
    CHECK_STR(bad.tz_name, "Europe/Madrid");
    CHECK_STR(bad.ntp_server, "pool.ntp.org");

    CHECK(settings_tz_valid("America/Havana", "CST5CDT,M3.2.0/0,M11.1.0/1"));
    CHECK(settings_tz_valid("Etc/GMT+5", "<-05>5"));
    CHECK(!settings_tz_valid("", "CET-1"));
    CHECK(!settings_tz_valid("Europe/Madrid", "CET -1"));
    CHECK(!settings_tz_valid("Europe/<script>", "CET-1"));

    CHECK(settings_ntp_valid("hora.roa.es"));
    CHECK(!settings_ntp_valid(""));
    CHECK(!settings_ntp_valid("bad host"));
    CHECK(!settings_ntp_valid(".x"));

    char small[4];
    CHECK(!settings_copy_str(small, sizeof(small), "abcdef"));
    CHECK_STR(small, "abc");
}
