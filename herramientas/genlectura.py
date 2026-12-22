#!/usr/bin/env python3
"""genlectura — las letras del LECTOR, en mapa de bits de 1 bit.

Aparte de genfuente porque la letra de leer pide dos cosas que las de los menús
no: el ajuste a píxel de FreeType en modo mono (los remates de una serifa a 24 px
sin grises salen o no salen según eso) y todos los signos que trae un libro de
verdad: comillas tipográficas, semirraya, voladitas, acentos de otras lenguas.

    pip install fonttools pillow
    herramientas/genlectura.py Literata.ttf   (la variable, de google/fonts, OFL)

Escribe firmware/nucleo/fuente_lectura.c con los cuatro tamaños.
"""
import sys, tempfile, os
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from PIL import ImageFont

TAMANOS = [21, 24, 28, 32]
SIGNOS = sorted(set(list(range(32, 127)) + [c for c in range(0xA1, 0x100) if c != 0xAD] +
    [0x152, 0x153, 0x160, 0x161, 0x178, 0x17D, 0x17E] +
    [0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2020, 0x2022,
     0x2026, 0x2039, 0x203A, 0x20AC]))

def main():
    f = instantiateVariableFont(TTFont(sys.argv[1]), dict(opsz=12, wght=500))
    tmp = tempfile.NamedTemporaryFile(suffix=".ttf", delete=False); f.save(tmp.name)
    mapa = f.getBestCmap()
    o = ["// GENERADO POR herramientas/genlectura.py. No editar a mano.", "//",
         "// Procedencia: Literata (Google/TypeTogether), licencia OFL 1.1, peso 500 y",
         "// cuerpo óptico 12. El 500 y no el 400: a 1 bit los trazos finos del normal se",
         "// quedan en un píxel y se rompen.", "", '#include "fuente.h"', ""]
    for px in TAMANOS:
        ft = ImageFont.truetype(tmp.name, px, layout_engine=ImageFont.Layout.BASIC)
        asc, desc = ft.getmetrics()
        bits, gl = bytearray(), []
        for cp in SIGNOS:
            if cp not in mapa: sys.exit(f"falta U+{cp:04X}")
            m, (ox, oy) = ft.getmask2(chr(cp), mode="1", anchor="ls")
            w, h = m.size
            if not m.getbbox(): w = h = 0
            gl.append((cp, w, h, ox, oy, round(ft.getlength(chr(cp), mode="1")), len(bits)))
            for y in range(h):
                fila = bytearray((w + 7) // 8)
                for x in range(w):
                    if m.getpixel((x, y)): fila[x // 8] |= 0x80 >> (x % 8)
                bits += fila
        assert len(bits) < 65536
        n = f"n0_fuente_lectura_{px}"
        o.append(f"static const uint8_t {n}_bits[] = {{")
        for i in range(0, len(bits), 16):
            o.append("    " + "".join(f"0x{b:02X}," for b in bits[i:i+16]))
        o += ["};", f"static const n0_glifo_t {n}_glifos[] = {{"]
        o += [f"    {{0x{c:04X}, {w}, {h}, {x}, {y}, {a}, {off}}}," for c, w, h, x, y, a, off in gl]
        o += ["};", f"const n0_fuente_t {n} = {{", f'    .nombre = "lectura {px}",',
              f"    .alto_linea = {asc+desc},", f"    .ascenso = {asc},", f"    .n_glifos = {len(gl)},",
              f"    .glifos = {n}_glifos,", f"    .bits = {n}_bits,", "};", ""]
        print(px, "alto", asc + desc, "bytes", len(bits))
    os.unlink(tmp.name)
    aqui = os.path.dirname(os.path.abspath(__file__))
    open(os.path.join(aqui, "../firmware/nucleo/fuente_lectura.c"), "w").write("\n".join(o))
main()
