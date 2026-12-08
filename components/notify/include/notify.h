// CCXBot · centro de notificaciones con persistencia (REQ-SIS-28..37)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "notify_core.h"

// Monta el almacenamiento, carga las notificaciones guardadas y arranca la tarea de guardado y caducidad.
// `path` es un fichero en un sistema de ficheros ya montado (p. ej. "/storage/notify.bin").
esp_err_t notify_init(const char *path);

// Publica una notificación (cualquier tarea). title/detail en UTF-8. expires = 0 si no caduca.
// Devuelve el resultado de la regla de REQ-SIS-30.
notify_result_t notify_post(const char *source, const char *ext_id, notify_prio_t prio, const char *title,
                            const char *detail, int64_t expires);

bool notify_mark_read(uint32_t seq);
bool notify_delete(uint32_t seq);
void notify_clear(void);

// Contador que cambia con cada modificación: la interfaz lo consulta para saber si debe redibujar.
uint32_t notify_version(void);
int notify_unread(void);
int notify_max_unread_prio(void);
// Referencias de la más reciente a la más antigua.
int notify_list(uint32_t *out, int max);
// Copia de una notificación. false si ya no existe.
bool notify_get(uint32_t seq, notify_item_t *out);

// Saca la siguiente notificación pendiente de avisar (banner y sonido, REQ-SIS-33). false si no hay.
bool notify_pop_alert(uint32_t *seq);
