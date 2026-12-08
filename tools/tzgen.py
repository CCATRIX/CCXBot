#!/usr/bin/env python3
"""CCXBot · genera components/clock/tz_db.c a partir de zones.csv de posix_tz_db (MIT, nayarsystems).

REQ-SIS-05 y REQ-SIS-16: zona horaria por nombre IANA, traducida a su regla POSIX por una tabla incluida en el
firmware. Fuente: https://github.com/nayarsystems/posix_tz_db (licencia MIT), commit fijado en TZ_COMMIT.

Uso: tools/tzgen.py <zones.csv> components/clock/tz_db.c
"""
import csv
import sys

TZ_COMMIT = "93447c0ddac304ca6672a5fd905261c7e8905159"


def main():
    rows = sorted(csv.reader(open(sys.argv[1], newline="")), key=lambda r: r[0])
    out = [
        "// CCXBot · tabla IANA → POSIX. Generado por tools/tzgen.py: no editar a mano. REQ-SIS-05, REQ-SIS-16",
        f"// Fuente: github.com/nayarsystems/posix_tz_db, commit {TZ_COMMIT} (licencia MIT, Nayar Systems).",
        '#include "tz_db.h"',
        "",
        "const tz_entry_t tz_db[] = {",
    ]
    for name, posix in rows:
        out.append(f'    {{"{name}", "{posix}"}},')
    out += ["};", "", f"const unsigned tz_db_count = {len(rows)};", ""]
    open(sys.argv[2], "w").write("\n".join(out))
    print(f"{len(rows)} zonas")


if __name__ == "__main__":
    main()
