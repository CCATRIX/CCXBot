// REQ-SIS-16, REQ-SIS-18, REQ-SIS-20
#include <stdint.h>
#include "check.h"
#include "net_logic.h"

void test_net(void)
{
    printf("net\n");
    CHECK(!net_ssid_valid(""));
    CHECK(net_ssid_valid("a"));
    CHECK(net_ssid_valid("12345678901234567890123456789012"));   // 32 bytes
    CHECK(!net_ssid_valid("123456789012345678901234567890123")); // 33
    CHECK(net_ssid_valid("Café-Señal"));                         // UTF-8 válido en bytes

    CHECK(net_pass_valid(""));
    CHECK(!net_pass_valid("1234567"));
    CHECK(net_pass_valid("12345678"));
    CHECK(net_pass_valid("123456789012345678901234567890123456789012345678901234567890123")); // 63
    char hex64[65];
    memset(hex64, 'a', 64);
    hex64[64] = '\0';
    CHECK(net_pass_valid(hex64));
    hex64[10] = 'z';
    CHECK(!net_pass_valid(hex64));
    CHECK(!net_pass_valid("contraseña"));  // WPA2: solo ASCII imprimible

    // Campo fijo de 32 bytes sin terminador (lección de weather)
    uint8_t field[32];
    const char *n32 = "12345678901234567890123456789012";
    CHECK(net_put_field(field, sizeof(field), n32) == 32);
    char back[33];
    net_get_field(back, field, sizeof(field));
    CHECK_STR(back, n32);
    CHECK(net_put_field(field, sizeof(field), "ab") == 2 && field[2] == 0 && field[31] == 0);

    // REQ-SIS-18
    CHECK(net_backoff_ms(1, 0) == 1000);
    CHECK(net_backoff_ms(8, 9000) == 1000);
    CHECK(net_backoff_ms(9, 10000) == 3000);
    CHECK(net_backoff_ms(30, 119999) == 3000);
    CHECK(net_backoff_ms(31, 120000) == 30000);
    CHECK(net_backoff_ms(2, 200000) == 30000);

    // REQ-SIS-16: 8 caracteres sin los que se confunden
    uint8_t rnd[NET_AP_PASS_LEN] = {0, 11, 14, 24, 255, 31, 32, 100};
    char pass[NET_AP_PASS_LEN + 1];
    net_make_ap_pass(pass, rnd);
    CHECK(strlen(pass) == 8);
    CHECK(strpbrk(pass, "lo01IO") == NULL);
    CHECK(net_pass_valid(pass));
}
