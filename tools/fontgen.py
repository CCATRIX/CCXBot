#!/usr/bin/env python3
"""CCXBot · conversor de fuentes TTF al formato nativo de LVGL 9 (lv_font_fmt_txt), sin kerning.

SPEC-003, REQ-SIS-14 y Decisiones (tipografía): Space Grotesk para la hora y los títulos e IBM Plex Sans para
el texto. Ambas tienen licencia SIL OFL 1.1 (sus licencias están en main/fonts/).

Rasteriza cada glifo con FreeType (a través de Pillow), lo cuantiza a 4 bits por píxel y escribe un .c con
los mismos campos que genera lv_font_conv: bitmaps empaquetados sin relleno (stride 0), descriptores y cmaps.
Los símbolos de LVGL (LV_SYMBOL_*) no se incluyen: cada fuente usa una Montserrat integrada como respaldo.

Uso: tools/fontgen.py <directorio con los TTF> <directorio de salida>
Los TTF se descargan de sus repos oficiales (ver FONTS más abajo y tools/fonts.sh).
"""
import hashlib
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ASCII = [chr(c) for c in range(0x20, 0x7F)]
LATIN1 = [chr(c) for c in range(0xA0, 0x100)]

# nombre, fichero TTF, tamaño en px, caracteres, fuente de respaldo de LVGL
FONTS = [
    ("ccx_font_clock", "SpaceGrotesk-Medium.ttf", 112, list("0123456789:- "), None),
    ("ccx_font_title", "SpaceGrotesk-Medium.ttf", 32, ASCII + LATIN1, "lv_font_montserrat_20"),
    ("ccx_font_body", "IBMPlexSans-Regular.ttf", 22, ASCII + LATIN1, "lv_font_montserrat_20"),
    ("ccx_font_small", "IBMPlexSans-Regular.ttf", 18, ASCII + LATIN1, "lv_font_montserrat_14"),
]


def ranges(codes):
    """Agrupa códigos consecutivos en rangos (cmap formato 0 tiny)."""
    out = []
    for c in codes:
        if out and c == out[-1][0] + out[-1][1]:
            out[-1][1] += 1
        else:
            out.append([c, 1])
    return out


def render(font, ch):
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    adv = font.getlength(ch)
    w, h = max(0, x1 - x0), max(0, y1 - y0)
    if w == 0 or h == 0 or ch == " ":
        return adv, 0, 0, 0, 0, []
    img = Image.new("L", (w, h), 0)
    ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
    px = [v >> 4 for v in img.getdata()]  # 4 bpp
    return adv, w, h, x0, -y1, px


def pack4(px):
    out = bytearray()
    for i in range(0, len(px), 2):
        hi = px[i]
        lo = px[i + 1] if i + 1 < len(px) else 0
        out.append((hi << 4) | lo)
    return out


def gen(name, ttf, size, chars, fallback):
    font = ImageFont.truetype(str(ttf), size)
    ascent, descent = font.getmetrics()
    codes = sorted({ord(c) for c in chars})
    bitmap = bytearray()
    dscs = []
    max_top, min_bottom = 0, 0
    for c in codes:
        adv, w, h, ox, oy, px = render(font, chr(c))
        dscs.append((len(bitmap), round(adv * 16), w, h, ox, oy, chr(c)))
        bitmap += pack4(px)
        if h:
            max_top = max(max_top, oy + h)
            min_bottom = min(min_bottom, oy)
    line_height = max(ascent, max_top) + max(descent, -min_bottom)
    base_line = max(descent, -min_bottom)

    L = []
    L.append(f"// CCXBot · {name}: {ttf.name} a {size} px, 4 bpp, {len(codes)} glifos. Generado por tools/fontgen.py:")
    L.append("// no editar a mano. Licencia de la tipografía: SIL OFL 1.1 (main/fonts/). REQ-SIS-14")
    L.append('#include "lvgl.h"\n')
    if fallback:
        L.append(f"extern const lv_font_t {fallback};\n")
    L.append("static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {")
    for i in range(0, len(bitmap), 24):
        L.append("    " + ", ".join(f"0x{b:02x}" for b in bitmap[i:i + 24]) + ",")
    if not bitmap:
        L.append("    0x00,")
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {")
    L.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0}, /* id 0 reservado */")
    for bi, adv, w, h, ox, oy, ch in dscs:
        label = f"U+{ord(ch):04X}"
        L.append(f"    {{.bitmap_index = {bi}, .adv_w = {adv}, .box_w = {w}, .box_h = {h}, .ofs_x = {ox}, .ofs_y = {oy}}}, /* {label} */")
    L.append("};\n")
    rs = ranges(codes)
    L.append("static const lv_font_fmt_txt_cmap_t cmaps[] = {")
    gid = 1
    for start, length in rs:
        L.append(f"    {{.range_start = {start}, .range_length = {length}, .glyph_id_start = {gid}, .unicode_list = NULL,"
                 f" .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}},")
        gid += length
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_dsc_t font_dsc = {")
    L.append("    .glyph_bitmap = glyph_bitmap,\n    .glyph_dsc = glyph_dsc,\n    .cmaps = cmaps,\n    .kern_dsc = NULL,")
    L.append(f"    .kern_scale = 0,\n    .cmap_num = {len(rs)},\n    .bpp = 4,\n    .kern_classes = 0,\n    .bitmap_format = 0,")
    L.append("    .stride = 0,\n};\n")
    L.append(f"const lv_font_t {name} = {{")
    L.append("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
    L.append(f"    .line_height = {line_height},\n    .base_line = {base_line},\n    .subpx = LV_FONT_SUBPX_NONE,")
    L.append("    .underline_position = -1,\n    .underline_thickness = 1,")
    L.append(f"    .fallback = {'&' + fallback if fallback else 'NULL'},")
    L.append("    .dsc = &font_dsc,\n};")
    return "\n".join(L) + "\n", len(bitmap)


def main():
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    dst.mkdir(parents=True, exist_ok=True)
    for name, ttf, size, chars, fb in FONTS:
        path = src / ttf
        code, nbytes = gen(name, path, size, chars, fb)
        (dst / f"{name}.c").write_text(code)
        digest = hashlib.sha256(path.read_bytes()).hexdigest()[:16]
        print(f"{name}: {ttf} {size}px, bitmap {nbytes} B, ttf sha256 {digest}")


if __name__ == "__main__":
    main()
