// CCXBot · centro de notificaciones: reglas (REQ-SIS-28..32). Sin dependencias de ESP-IDF.
#include "notify_core.h"

#include <string.h>

static void copy(char *dst, size_t size, const char *src)
{
    size_t n = strnlen(src, size - 1);
    memcpy(dst, src, n);
    dst[n] = '\0';
}

void notify_core_init(notify_store_t *st)
{
    memset(st, 0, sizeof(*st));
    st->next_seq = 1;
}

static notify_item_t *find_ext(notify_store_t *st, const char *source, const char *ext_id)
{
    for (int i = 0; i < NOTIFY_MAX; i++) {
        notify_item_t *it = &st->items[i];
        if (it->seq && strcmp(it->source, source) == 0 && strcmp(it->ext_id, ext_id) == 0) {
            return it;
        }
    }
    return NULL;
}

static notify_item_t *find_seq(notify_store_t *st, uint32_t seq)
{
    if (seq == 0) {
        return NULL;
    }
    for (int i = 0; i < NOTIFY_MAX; i++) {
        if (st->items[i].seq == seq) {
            return &st->items[i];
        }
    }
    return NULL;
}

// REQ-SIS-32: con el centro lleno se descarta la leída más antigua; si todas están sin leer, la de menor
// prioridad y, a igual prioridad, la más antigua.
static notify_item_t *victim(notify_store_t *st)
{
    notify_item_t *v = NULL;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        notify_item_t *it = &st->items[i];
        if (it->read && (!v || it->seq < v->seq)) {
            v = it;
        }
    }
    if (v) {
        return v;
    }
    for (int i = 0; i < NOTIFY_MAX; i++) {
        notify_item_t *it = &st->items[i];
        if (!v || it->prio < v->prio || (it->prio == v->prio && it->seq < v->seq)) {
            v = it;
        }
    }
    return v;
}

notify_result_t notify_core_post(notify_store_t *st, const notify_item_t *in, int64_t now, uint32_t *seq_out)
{
    if (!in->source[0] || !in->title[0] || in->prio > NOTIFY_PRIO_URGENT) {
        return NOTIFY_REJECTED;
    }
    notify_item_t *it = in->ext_id[0] ? find_ext(st, in->source, in->ext_id) : NULL;
    if (it) {
        // REQ-SIS-30: se actualiza en lugar de duplicar. Vuelve a «no leída» solo si sube de prioridad o cambia
        // el título.
        bool alert = in->prio > it->prio || strcmp(in->title, it->title) != 0;
        it->prio = in->prio;
        it->expires = in->expires;
        copy(it->title, sizeof(it->title), in->title);
        copy(it->detail, sizeof(it->detail), in->detail);
        if (alert) {
            it->read = 0;
            it->time = now;
            it->seq = st->next_seq++;  // sube al principio de la lista
        }
        if (seq_out) {
            *seq_out = it->seq;
        }
        return alert ? NOTIFY_UPDATED_ALERT : NOTIFY_UPDATED_SILENT;
    }
    it = NULL;
    for (int i = 0; i < NOTIFY_MAX && !it; i++) {
        if (st->items[i].seq == 0) {
            it = &st->items[i];
        }
    }
    if (!it) {
        it = victim(st);
    }
    memset(it, 0, sizeof(*it));
    copy(it->source, sizeof(it->source), in->source);
    copy(it->ext_id, sizeof(it->ext_id), in->ext_id);
    copy(it->title, sizeof(it->title), in->title);
    copy(it->detail, sizeof(it->detail), in->detail);
    it->prio = in->prio;
    it->expires = in->expires;
    it->time = now;
    it->read = 0;
    it->seq = st->next_seq++;
    if (seq_out) {
        *seq_out = it->seq;
    }
    return NOTIFY_ADDED;
}

bool notify_core_mark_read(notify_store_t *st, uint32_t seq)
{
    notify_item_t *it = find_seq(st, seq);
    if (!it || it->read) {
        return false;
    }
    it->read = 1;
    return true;
}

bool notify_core_delete(notify_store_t *st, uint32_t seq)
{
    notify_item_t *it = find_seq(st, seq);
    if (!it) {
        return false;
    }
    memset(it, 0, sizeof(*it));
    return true;
}

void notify_core_clear(notify_store_t *st)
{
    uint32_t next = st->next_seq;
    memset(st->items, 0, sizeof(st->items));
    st->next_seq = next;
}

int notify_core_expire(notify_store_t *st, int64_t now)
{
    if (now <= 0) {
        return 0;
    }
    int n = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        notify_item_t *it = &st->items[i];
        if (it->seq && it->expires > 0 && it->expires <= now) {
            memset(it, 0, sizeof(*it));
            n++;
        }
    }
    return n;
}

int notify_core_count(const notify_store_t *st)
{
    int n = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        n += st->items[i].seq != 0;
    }
    return n;
}

int notify_core_unread(const notify_store_t *st)
{
    int n = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        n += st->items[i].seq != 0 && !st->items[i].read;
    }
    return n;
}

int notify_core_max_unread_prio(const notify_store_t *st)
{
    int p = -1;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        const notify_item_t *it = &st->items[i];
        if (it->seq && !it->read && it->prio > p) {
            p = it->prio;
        }
    }
    return p;
}

int notify_core_list(const notify_store_t *st, uint32_t *out, int max)
{
    int n = 0;
    for (int i = 0; i < NOTIFY_MAX; i++) {
        if (st->items[i].seq) {
            // inserción ordenada por seq descendente (más reciente primero)
            uint32_t s = st->items[i].seq;
            int j = n < max ? n : max - 1;
            if (n >= max && s < out[max - 1]) {
                continue;
            }
            while (j > 0 && out[j - 1] < s) {
                out[j] = out[j - 1];
                j--;
            }
            out[j] = s;
            if (n < max) {
                n++;
            }
        }
    }
    return n;
}

const notify_item_t *notify_core_get(const notify_store_t *st, uint32_t seq)
{
    return find_seq((notify_store_t *)st, seq);
}
