// CCXBot · búsqueda en la tabla IANA → POSIX (REQ-SIS-05, REQ-SIS-16)
#include <string.h>
#include "tz_db.h"

const char *tz_db_lookup(const char *name)
{
    // Búsqueda binaria: la tabla está ordenada por nombre (tools/tzgen.py).
    unsigned lo = 0, hi = tz_db_count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        int c = strcmp(name, tz_db[mid].name);
        if (c == 0) {
            return tz_db[mid].posix;
        }
        if (c < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return NULL;
}
