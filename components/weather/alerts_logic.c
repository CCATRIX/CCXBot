// CCXBot · avisos de Meteoalarm: análisis en streaming del feed Atom/CAP (REQ-CLI-07)
#include "alerts_logic.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "weather_logic.h"

void wx_alerts_begin(wx_alerts_parser_t *p, char *buf, size_t cap, const char *zone, int64_t now)
{
    memset(p, 0, sizeof(*p));
    p->buf = buf;
    p->cap = cap;
    p->now = now;
    snprintf(p->zone, sizeof(p->zone), "%s", zone ? zone : "");
}

static bool ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    }
    return *a == *b;
}

static bool icontains(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    if (!n) return false;
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < n && hay[i] && tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == n) return true;
    }
    return false;
}

bool wx_alert_zone_match(const char *zone, const char *code, const char *area)
{
    if (!zone || !*zone) return false;
    return (code && ieq(zone, code)) || (area && icontains(area, zone));
}

int wx_alert_prio(const char *sev)
{
    if (!sev) return 0;
    if (ieq(sev, "Extreme")) return 2;
    if (ieq(sev, "Severe")) return 1;
    return 0;  // Minor, Moderate, Unknown
}

// Texto del elemento <tag>…</tag> dentro de [s, e), con las entidades XML básicas resueltas. false si no está.
static bool tag_text(const char *s, const char *e, const char *tag, char *out, size_t size)
{
    char open[40], close[40];
    snprintf(open, sizeof(open), "<%s>", tag);
    snprintf(close, sizeof(close), "</%s>", tag);
    size_t ol = strlen(open);
    const char *a = NULL;
    for (const char *p = s; p + ol <= e; p++) {
        if (!memcmp(p, open, ol)) {
            a = p + ol;
            break;
        }
    }
    if (!a) return false;
    size_t cl = strlen(close);
    const char *b = NULL;
    for (const char *p = a; p + cl <= e; p++) {
        if (!memcmp(p, close, cl)) {
            b = p;
            break;
        }
    }
    if (!b) return false;
    size_t o = 0;
    for (const char *p = a; p < b && o + 1 < size;) {
        static const struct {
            const char *ent;
            char c;
        } E[] = {{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
        bool done = false;
        if (*p == '&') {
            for (size_t i = 0; i < sizeof(E) / sizeof(E[0]); i++) {
                size_t l = strlen(E[i].ent);
                if (p + l <= b && !memcmp(p, E[i].ent, l)) {
                    out[o++] = E[i].c;
                    p += l;
                    done = true;
                    break;
                }
            }
        }
        if (!done) out[o++] = *p++;
    }
    if (o + 1 >= size) {
        // Truncado: sin dejar un carácter UTF-8 a medias (se quita el último entero o partido)
        while (o > 0 && ((unsigned char)out[o - 1] & 0xC0) == 0x80) o--;
        if (o > 0 && ((unsigned char)out[o - 1] & 0x80)) o--;
    }
    out[o] = 0;
    return true;
}

// <cap:geocode><valueName>EMMA_ID</valueName><value>ES094</value></cap:geocode>
static void emma_id(const char *s, const char *e, char *out, size_t size)
{
    out[0] = 0;
    const char *p = s;
    while (p < e) {
        const char *g = strstr(p, "<cap:geocode>");
        if (!g || g >= e) return;
        const char *ge = strstr(g, "</cap:geocode>");
        if (!ge || ge > e) return;
        char name[24];
        if (tag_text(g, ge, "valueName", name, sizeof(name)) && !strcmp(name, "EMMA_ID")) {
            tag_text(g, ge, "value", out, size);
            return;
        }
        p = ge;
    }
}

static void parse_entry(wx_alerts_parser_t *p, const char *s, const char *e)
{
    p->entries++;
    wx_alert_t a = {0};
    char type[16] = "", status[16] = "", t[40];
    emma_id(s, e, a.code, sizeof(a.code));
    tag_text(s, e, "cap:areaDesc", a.area, sizeof(a.area));
    if (!wx_alert_zone_match(p->zone, a.code, a.area)) return;
    tag_text(s, e, "cap:message_type", type, sizeof(type));
    tag_text(s, e, "cap:status", status, sizeof(status));
    if (!strcmp(type, "Cancel") || (status[0] && strcmp(status, "Actual"))) return;
    if (tag_text(s, e, "cap:expires", t, sizeof(t))) a.expires = wx_parse_iso8601(t);
    if (a.expires > 0 && a.expires <= p->now) return;  // caducado
    if (tag_text(s, e, "cap:onset", t, sizeof(t)) || tag_text(s, e, "cap:effective", t, sizeof(t))) {
        a.onset = wx_parse_iso8601(t);
    }
    tag_text(s, e, "cap:severity", a.severity, sizeof(a.severity));
    tag_text(s, e, "cap:identifier", a.id, sizeof(a.id));
    if (tag_text(s, e, "title", a.title, sizeof(a.title))) {
        char *cut = strstr(a.title, " issued for ");  // «Yellow Rain Warning issued for Spain - …»
        if (cut) *cut = 0;
    } else {
        tag_text(s, e, "cap:event", a.title, sizeof(a.title));
    }
    if (tag_text(s, e, "cap:sent", t, sizeof(t))) a.sent = wx_parse_iso8601(t);
    if (!a.id[0]) return;
    for (int i = 0; i < p->n; i++) {
        wx_alert_t *b = &p->alerts[i];
        // Mismo identificador (una entrada por zona o código): una sola vez
        if (!strcmp(b->id, a.id)) return;
        // Aviso reemitido: misma zona y título con intervalos que se solapan. Queda la emisión más reciente.
        bool overlap = (a.onset <= 0 || b->expires <= 0 || a.onset < b->expires) &&
                       (b->onset <= 0 || a.expires <= 0 || b->onset < a.expires);
        if (!strcmp(b->code, a.code) && !strcmp(b->title, a.title) && overlap) {
            if (a.sent > b->sent) *b = a;
            return;
        }
    }
    if (p->n < WX_ALERTS_MAX) {
        p->alerts[p->n++] = a;
    }
}

bool wx_alerts_feed(wx_alerts_parser_t *p, const char *data, size_t len)
{
    bool fit = true;
    while (len > 0) {
        size_t room = p->cap - 1 - p->len;
        size_t k = len < room ? len : room;
        memcpy(p->buf + p->len, data, k);
        p->len += k;
        p->buf[p->len] = 0;
        data += k;
        len -= k;

        // Procesa las entradas completas y descarta lo ya leído
        char *start = p->buf;
        for (;;) {
            char *a = strstr(start, "<entry>");
            if (!a) break;
            char *b = strstr(a, "</entry>");
            if (!b) {
                start = a;
                break;
            }
            parse_entry(p, a, b);
            start = b + 8;
        }
        if (start == p->buf && p->len == p->cap - 1) {
            // Una entrada no cabe: se descarta hasta el siguiente <entry>
            fit = false;
            char *next = strstr(p->buf + 1, "<entry>");
            start = next ? next : p->buf + p->len;
        } else if (!strstr(start, "<entry>")) {
            // Sin entrada abierta: basta con guardar la cola por si «<entry>» quedó partido
            size_t rest = strlen(start);
            if (rest > 8) start += rest - 8;
        }
        size_t keep = p->len - (size_t)(start - p->buf);
        memmove(p->buf, start, keep);
        p->len = keep;
        p->buf[p->len] = 0;
    }
    return fit;
}
