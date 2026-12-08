#!/usr/bin/env python3
"""CCXBot · captura de la pantalla activa por la consola (REQ-CLI-13).

Envía la orden «snap» a la placa, recibe la imagen RGB565 en base64 y la guarda como PNG (con la máscara del círculo
de la pantalla) en build/. Uso:

    python3 tools/snap.py [nombre] [--port /dev/ttyACM0] [--cmd "orden"]...

--cmd envía antes órdenes de consola (por ejemplo «swipe» para cambiar de pantalla sin tocar la placa).
Requiere pyserial y Pillow. No abre el puerto si otro programa (idf.py monitor) lo está usando.
"""
import argparse
import base64
import os
import re
import sys
import time

import serial
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("name", nargs="?", default="snap")
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--cmd", action="append", default=[], help="orden de consola previa (repetible)")
    ap.add_argument("--wait", type=float, default=1.0, help="segundos tras las órdenes previas")
    args = ap.parse_args()

    s = serial.Serial(args.port, 115200, timeout=0.2)
    for c in args.cmd:
        s.write((c + "\r\n").encode())
        time.sleep(0.4)
    if args.cmd:
        time.sleep(args.wait)
    s.reset_input_buffer()
    s.write(b"snap\r\n")

    buf = b""
    t0 = time.time()
    while b"SNAP END" not in buf and time.time() - t0 < 60:
        buf += s.read(65536)
    s.close()
    text = buf.decode("ascii", "replace")
    start = text.find("SNAP BEGIN")
    end = text.find("SNAP END")
    if start < 0 or end < 0:
        sys.exit("no snapshot received")
    lines = text[start:end].splitlines()
    _, _, w, h, stride = lines[0].split()[:5]
    w, h, stride = int(w), int(h), int(stride)
    # La placa envía 57 bytes por línea (76 caracteres). Un log de otra tarea puede colarse a mitad de línea:
    # cualquier línea que no cuadre invalida la captura (si no, la imagen sale desplazada y con colores falsos).
    total = stride * h
    # Solo líneas de base64 puro: los logs (y el «Backtrace:» del aviso del watchdog durante el volcado) se descartan
    chunks = [l.strip() for l in lines[1:] if re.fullmatch(r"[A-Za-z0-9+/=]+", l.strip())]
    expect = (total + 56) // 57
    last_len = 4 * ((total - 57 * (expect - 1) + 2) // 3)
    b64 = set(b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=")
    bad = len(chunks) != expect or any(
        len(c) != (last_len if i == expect - 1 else 76) or not set(c.encode()) <= b64 for i, c in enumerate(chunks))
    if bad:
        sys.exit(f"corrupted snapshot: {len(chunks)} of {expect} lines, retry")
    data = base64.b64decode("".join(chunks))

    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        row = data[y * stride : y * stride + w * 2]
        for x in range(w):
            v = row[2 * x] | (row[2 * x + 1] << 8)
            px[x, y] = (((v >> 11) & 0x1F) * 255 // 31, ((v >> 5) & 0x3F) * 255 // 63, (v & 0x1F) * 255 // 31)
    # Máscara del círculo visible
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, w - 1, h - 1), fill=255)
    out = Image.new("RGB", (w, h), (40, 40, 40))
    out.paste(img, (0, 0), mask)
    os.makedirs(os.path.join(ROOT, "build", "snaps"), exist_ok=True)
    path = os.path.join(ROOT, "build", "snaps", args.name + ".png")
    out.save(path)
    print(path)


if __name__ == "__main__":
    main()
