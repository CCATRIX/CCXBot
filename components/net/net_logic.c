// CCXBot · red: lógica pura (REQ-SIS-16, REQ-SIS-18, REQ-SIS-20). Sin dependencias de ESP-IDF.
#include "net_logic.h"

#include <ctype.h>
#include <string.h>

bool net_ssid_valid(const char *ssid)
{
    size_t n = strnlen(ssid, NET_SSID_MAX + 1);
    return n >= 1 && n <= NET_SSID_MAX;
}

bool net_pass_valid(const char *pass)
{
    size_t n = strnlen(pass, NET_PASS_MAX + 1);
    if (n == 0) {
        return true;  // red abierta
    }
    if (n == 64) {
        for (size_t i = 0; i < n; i++) {
            if (!isxdigit((unsigned char)pass[i])) {
                return false;
            }
        }
        return true;  // PSK en hexadecimal
    }
    if (n < 8 || n > 63) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)pass[i];
        if (c < 0x20 || c > 0x7E) {
            return false;  // WPA2 exige ASCII imprimible
        }
    }
    return true;
}

size_t net_put_field(uint8_t *field, size_t field_size, const char *src)
{
    size_t n = strnlen(src, field_size);
    memset(field, 0, field_size);
    memcpy(field, src, n);
    return n;
}

void net_get_field(char *dst, const uint8_t *field, size_t field_size)
{
    size_t n = strnlen((const char *)field, field_size);
    memcpy(dst, field, n);
    dst[n] = '\0';
}

uint32_t net_backoff_ms(int attempt, uint32_t elapsed_ms)
{
    if (elapsed_ms >= 120000) {
        return 30000;
    }
    return attempt <= 8 ? 1000 : 3000;
}

void net_make_ap_pass(char *out, const uint8_t random[NET_AP_PASS_LEN])
{
    static const char alphabet[] = "abcdefghijkmnpqrstuvwxyz23456789";  // 32 símbolos, sin l, o, 0, 1
    for (int i = 0; i < NET_AP_PASS_LEN; i++) {
        out[i] = alphabet[random[i] % (sizeof(alphabet) - 1)];
    }
    out[NET_AP_PASS_LEN] = '\0';
}
