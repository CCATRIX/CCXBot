// CCXBot · red: validación de credenciales, reintentos y contraseña del AP. Lógica pura, probada en host
// (REQ-SIS-16, REQ-SIS-18, REQ-SIS-20).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NET_SSID_MAX     32  // bytes, sin terminador (campo fijo del driver)
#define NET_PASS_MAX     64
#define NET_AP_PASS_LEN  8

// REQ-SIS-20: nombre de 1 a 32 bytes; contraseña vacía, de 8 a 63 caracteres imprimibles o de 64 hex.
bool net_ssid_valid(const char *ssid);
bool net_pass_valid(const char *pass);

// Copia una cadena a un campo fijo del driver (sin terminador obligatorio) y devuelve los bytes copiados.
// El resto del campo queda a cero (lección de weather con nombres de 32 bytes, REQ-SIS-20).
size_t net_put_field(uint8_t *field, size_t field_size, const char *src);
// Lee un campo fijo del driver a una cadena terminada; dst debe tener field_size + 1 bytes.
void net_get_field(char *dst, const uint8_t *field, size_t field_size);

// REQ-SIS-18: espera antes del reintento número `attempt` (1, 2, ...), con `elapsed_ms` desde el primer fallo:
// 1 s durante los 8 primeros, después 3 s, y tras 2 min sin éxito, 30 s.
uint32_t net_backoff_ms(int attempt, uint32_t elapsed_ms);

// REQ-SIS-16: contraseña de 8 caracteres del AP de configuración a partir de bytes aleatorios, sin caracteres que
// se confunden al leerlos (0/O, 1/l/I). out debe tener NET_AP_PASS_LEN + 1 bytes.
void net_make_ap_pass(char *out, const uint8_t random[NET_AP_PASS_LEN]);
