// CCXBot · centro de notificaciones: almacén y reglas. Lógica pura, probada en host (REQ-SIS-28..32).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define NOTIFY_MAX          50   // REQ-SIS-28
#define NOTIFY_SOURCE_MAX   12
#define NOTIFY_EXT_ID_MAX   64
#define NOTIFY_TITLE_MAX    96   // ≤ 40 caracteres visibles; bytes de sobra para UTF-8
#define NOTIFY_DETAIL_MAX   512  // ≤ 400 caracteres visibles

typedef enum {
    NOTIFY_PRIO_INFO = 0,
    NOTIFY_PRIO_WARNING = 1,
    NOTIFY_PRIO_URGENT = 2,
} notify_prio_t;

typedef struct {
    uint32_t seq;                     // orden de llegada y referencia estable para la interfaz (0 = hueco libre)
    char source[NOTIFY_SOURCE_MAX];   // "system", "weather", "pomodoro", "backend"...
    char ext_id[NOTIFY_EXT_ID_MAX];   // identificador dentro del origen (REQ-SIS-30)
    uint8_t prio;                     // notify_prio_t
    uint8_t read;                     // 0 = no leída
    int64_t time;                     // llegada, segundos UNIX (0 = hora desconocida)
    int64_t expires;                  // caducidad, segundos UNIX (0 = no caduca) (REQ-SIS-31)
    char title[NOTIFY_TITLE_MAX];
    char detail[NOTIFY_DETAIL_MAX];
} notify_item_t;

typedef struct {
    notify_item_t items[NOTIFY_MAX];
    uint32_t next_seq;
} notify_store_t;

typedef enum {
    NOTIFY_REJECTED = 0,       // datos inválidos
    NOTIFY_ADDED,              // nueva: hay que avisar (banner y sonido)
    NOTIFY_UPDATED_ALERT,      // actualizada y vuelve a «no leída»: hay que avisar
    NOTIFY_UPDATED_SILENT,     // actualizada sin cambios relevantes: no se avisa
} notify_result_t;

void notify_core_init(notify_store_t *st);

// Publica o actualiza (mismo source + ext_id) una notificación (REQ-SIS-30, REQ-SIS-32). Los campos seq, read y
// time de `in` se ignoran; `now` es la hora de llegada. *seq_out recibe la referencia de la notificación.
notify_result_t notify_core_post(notify_store_t *st, const notify_item_t *in, int64_t now, uint32_t *seq_out);

bool notify_core_mark_read(notify_store_t *st, uint32_t seq);
bool notify_core_delete(notify_store_t *st, uint32_t seq);
void notify_core_clear(notify_store_t *st);
// Retira las caducadas (REQ-SIS-31). Solo actúa si now es una hora válida (> 0). Devuelve cuántas retiró.
int notify_core_expire(notify_store_t *st, int64_t now);

int notify_core_count(const notify_store_t *st);
int notify_core_unread(const notify_store_t *st);
// Prioridad más alta entre las no leídas, o -1 si no hay (REQ-SIS-34).
int notify_core_max_unread_prio(const notify_store_t *st);
// Rellena out con las referencias de la más reciente a la más antigua. Devuelve cuántas (REQ-SIS-35).
int notify_core_list(const notify_store_t *st, uint32_t *out, int max);
const notify_item_t *notify_core_get(const notify_store_t *st, uint32_t seq);
