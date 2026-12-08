// REQ-SIS-28..32, AC-SIS-19
#include <stdlib.h>
#include "check.h"
#include "notify_core.h"

static notify_item_t mk(const char *src, const char *id, int prio, const char *title, int64_t exp)
{
    notify_item_t it;
    memset(&it, 0, sizeof(it));
    strcpy(it.source, src);
    strcpy(it.ext_id, id);
    strcpy(it.title, title);
    it.prio = (uint8_t)prio;
    it.expires = exp;
    return it;
}

void test_notify(void)
{
    printf("notify\n");
    notify_store_t *st = malloc(sizeof(*st));
    notify_core_init(st);
    uint32_t a, b, c;
    notify_item_t x = mk("system", "battery", NOTIFY_PRIO_WARNING, "Battery low", 0);
    CHECK(notify_core_post(st, &x, 1000, &a) == NOTIFY_ADDED);
    x = mk("console", "", NOTIFY_PRIO_INFO, "Hello", 0);
    CHECK(notify_core_post(st, &x, 1001, &b) == NOTIFY_ADDED);
    CHECK(notify_core_count(st) == 2 && notify_core_unread(st) == 2);
    CHECK(notify_core_max_unread_prio(st) == NOTIFY_PRIO_WARNING);

    // Orden: la más reciente primero
    uint32_t l[NOTIFY_MAX];
    CHECK(notify_core_list(st, l, NOTIFY_MAX) == 2 && l[0] == b && l[1] == a);

    // REQ-SIS-30 (AC-SIS-19): mismo id → se actualiza, sin duplicar
    notify_core_mark_read(st, a);
    x = mk("system", "battery", NOTIFY_PRIO_WARNING, "Battery low", 0);
    CHECK(notify_core_post(st, &x, 1002, &c) == NOTIFY_UPDATED_SILENT);
    CHECK(c == a && notify_core_count(st) == 2 && notify_core_get(st, a)->read == 1);
    x = mk("system", "battery", NOTIFY_PRIO_URGENT, "Battery critical", 0);
    CHECK(notify_core_post(st, &x, 1003, &c) == NOTIFY_UPDATED_ALERT);
    CHECK(c != a && notify_core_count(st) == 2);  // sube al principio con nueva referencia
    CHECK(notify_core_get(st, c)->read == 0 && notify_core_get(st, c)->prio == NOTIFY_PRIO_URGENT);
    CHECK(notify_core_list(st, l, NOTIFY_MAX) == 2 && l[0] == c);
    CHECK(notify_core_max_unread_prio(st) == NOTIFY_PRIO_URGENT);

    // Datos inválidos
    x = mk("", "", NOTIFY_PRIO_INFO, "x", 0);
    CHECK(notify_core_post(st, &x, 1, NULL) == NOTIFY_REJECTED);
    x = mk("s", "", 7, "x", 0);
    CHECK(notify_core_post(st, &x, 1, NULL) == NOTIFY_REJECTED);

    // REQ-SIS-31: caducidad (y nada con hora inválida)
    x = mk("weather", "w1", NOTIFY_PRIO_WARNING, "Wind", 2000);
    CHECK(notify_core_post(st, &x, 1500, &c) == NOTIFY_ADDED);
    CHECK(notify_core_expire(st, 0) == 0);
    CHECK(notify_core_expire(st, 1999) == 0);
    CHECK(notify_core_expire(st, 2000) == 1 && notify_core_get(st, c) == NULL);

    // Borrar y vaciar
    CHECK(notify_core_delete(st, b) && !notify_core_delete(st, b));
    notify_core_clear(st);
    CHECK(notify_core_count(st) == 0 && notify_core_max_unread_prio(st) == -1);

    // REQ-SIS-32: lleno → se descarta la leída más antigua
    char t[16];
    uint32_t first = 0, second = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        snprintf(t, sizeof(t), "n%d", i);
        x = mk("console", "", NOTIFY_PRIO_INFO, t, 0);
        notify_core_post(st, &x, 100 + i, &c);
        if (i == 0) first = c;
        if (i == 1) second = c;
    }
    CHECK(notify_core_count(st) == NOTIFY_MAX);
    notify_core_mark_read(st, second);
    x = mk("console", "", NOTIFY_PRIO_INFO, "new", 0);
    CHECK(notify_core_post(st, &x, 999, &c) == NOTIFY_ADDED);
    CHECK(notify_core_count(st) == NOTIFY_MAX);
    CHECK(notify_core_get(st, second) == NULL && notify_core_get(st, first) != NULL);

    // Todas sin leer → la de menor prioridad y más antigua
    notify_core_clear(st);
    uint32_t urgent_oldest = 0, info_oldest = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        snprintf(t, sizeof(t), "m%d", i);
        x = mk("console", "", i < 5 ? NOTIFY_PRIO_URGENT : NOTIFY_PRIO_INFO, t, 0);
        notify_core_post(st, &x, 100 + i, &c);
        if (i == 0) urgent_oldest = c;
        if (i == 5) info_oldest = c;
    }
    x = mk("console", "", NOTIFY_PRIO_WARNING, "w", 0);
    notify_core_post(st, &x, 999, &c);
    CHECK(notify_core_get(st, info_oldest) == NULL && notify_core_get(st, urgent_oldest) != NULL);

    // Títulos demasiado largos se truncan con terminador
    char longt[200];
    memset(longt, 'x', sizeof(longt) - 1);
    longt[199] = '\0';
    notify_item_t big;
    memset(&big, 0, sizeof(big));
    strcpy(big.source, "s");
    memcpy(big.title, longt, NOTIFY_TITLE_MAX - 1);
    notify_core_clear(st);
    CHECK(notify_core_post(st, &big, 5, &c) == NOTIFY_ADDED);
    CHECK(strlen(notify_core_get(st, c)->title) == NOTIFY_TITLE_MAX - 1);
    free(st);
}
