#!/usr/bin/env python3
"""CCXBot · hoja de expresiones de la cara (REQ-CAR-01).

Compila tools/facedump.c con la geometría y la pose de cada ojo de components/face, la vuelca en JSON y dibuja cada expresión a
466×466 sobre negro, con el círculo de la pantalla marcado. Uso: tools/facesheet.py salida.png
El dibujo sigue las mismas reglas que main/ui/ui_face.c: óvalo naranja, reflejo blanco, párpado superior negro
inclinado, corte inferior en media luna (feliz) y espiral (mareado).
"""
import json, math, os, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = 466
SS = 3  # supermuestreo
ORANGE = (0xF2, 0x8C, 0x28)  # REQ-VIS-03
WHITE = (255, 255, 255)

def load():
    with tempfile.TemporaryDirectory() as d:
        exe = os.path.join(d, "facedump")
        subprocess.check_call(["cc", "-std=c11", "-Wall", "-I", os.path.join(ROOT, "components/face/include"),
                               os.path.join(ROOT, "tools/facedump.c"),
                               os.path.join(ROOT, "components/face/face_geom.c"),
                               os.path.join(ROOT, "components/face/face_anim.c"), "-lm", "-o", exe])
        return json.loads(subprocess.check_output([exe]))

def draw_eye(dr, cx, cy, e, outer_sign, angle_extra=0):
    k = SS
    w, h = e["w"], e["h"]
    x0, y0 = cx - w / 2, cy - h / 2
    a = 1 - e["spiral"]
    if a > 0.01:
        col = tuple(int(c * a) for c in ORANGE)
        dr.rounded_rectangle([x0 * k, y0 * k, (x0 + w) * k, (y0 + h) * k], radius=e["radius"] * k, fill=col)
        if e["glint"] > 0:
            g = e["glint"]; gx = cx + e["glint_dx"]; gy = cy + e["glint_dy"]
            dr.ellipse([(gx - g / 2) * k, (gy - g / 2) * k, (gx + g / 2) * k, (gy + g / 2) * k],
                       fill=tuple(int(c * a) for c in WHITE))
        if e["lid"] > 0:
            # línea del párpado: pasa por (cx, y0 + lid*h); baja hacia el exterior con lid_angle
            ly = y0 + e["lid"] * h
            t = math.tan(math.radians(e["lid_angle"]))
            m = 30
            xl, xr = x0 - m, x0 + w + m
            yl = ly + (cx - xl) * t * (1 if outer_sign < 0 else -1)
            yr = ly + (xr - cx) * t * (1 if outer_sign > 0 else -1)
            dr.polygon([(xl * k, (y0 - m) * k), (xr * k, (y0 - m) * k), (xr * k, yr * k), (xl * k, yl * k)],
                       fill=(0, 0, 0))
        if e["cut"] > 0:
            top = y0 + e["cut"] * h
            dr.ellipse([(x0 - 4) * k, top * k, (x0 + w + 4) * k, (top + h * 1.1) * k], fill=(0, 0, 0))
    if e["spiral"] > 0.01:
        col = tuple(int(c * e["spiral"]) for c in ORANGE)
        r = w / 2
        pts = []
        turns = 2.6
        for i in range(400):
            th = i / 399 * turns * 2 * math.pi
            rr = r * i / 399
            pts.append(((cx + rr * math.cos(th * outer_sign + angle_extra)) * k,
                        (cy + rr * math.sin(th * outer_sign + angle_extra)) * k))
        rw = 5.5 * k  # trazo de 11 px con extremos redondos, dibujado como discos solapados
        for i in range(len(pts) - 1):
            (xa, ya), (xb, yb) = pts[i], pts[i + 1]
            n = max(1, int(math.hypot(xb - xa, yb - ya) / (rw / 2)))
            for j in range(n + 1):
                x = xa + (xb - xa) * j / n; y = ya + (yb - ya) * j / n
                dr.ellipse([x - rw, y - rw, x + rw, y + rw], fill=col)

def render(g):
    im = Image.new("RGB", (S * SS, S * SS), (0, 0, 0))
    dr = ImageDraw.Draw(im)
    for side, sign in (("left", -1), ("right", 1)):
        e = g[side]  # ya compuesto por face_eye_compose: centro, tamaño y reflejo como en el firmware
        draw_eye(dr, e["cx"], e["cy"], e, sign)
    im = im.resize((S, S), Image.LANCZOS)
    d2 = ImageDraw.Draw(im)
    d2.ellipse([0, 0, S - 1, S - 1], outline=(60, 60, 60), width=2)  # borde de la pantalla redonda
    return im

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "facesheet.png"
    geoms = load()
    cols = 4
    rows = (len(geoms) + cols - 1) // cols
    pad, label = 20, 34
    sheet = Image.new("RGB", (cols * (S + pad) + pad, rows * (S + pad + label) + pad), (24, 24, 24))
    font = ImageFont.load_default(size=24)
    d = ImageDraw.Draw(sheet)
    for i, g in enumerate(geoms):
        x = pad + (i % cols) * (S + pad)
        y = pad + (i // cols) * (S + pad + label)
        sheet.paste(render(g), (x, y + label))
        d.text((x, y), g["name"], fill=(230, 230, 230), font=font)
    sheet.save(out)
    print(out)

if __name__ == "__main__":
    main()
