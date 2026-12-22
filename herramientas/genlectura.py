#!/usr/bin/env python3
"""genlectura — las letras del LECTOR, en mapa de bits de 1 bit.

Aparte de genfuente porque la letra de leer pide dos cosas que las de los menús
no: todos los signos que trae un libro de verdad (comillas tipográficas, semirraya,
voladitas, acentos de otras lenguas) y que las letras de un renglón SE APOYEN Y
LLEGUEN A LA MISMA ALTURA.

Esto último no sale solo. Sin ajuste, la u, la v, la x y la z salían un píxel más
bajas que la a o la n en tres de los cuatro tamaños, y a 1 bit un píxel se ve: el
renglón baila. El autoajuste «light» de FreeType encaja en la rejilla las alturas
comunes de la fuente (base, altura de la x, mayúsculas) sin tocar los anchos. Al
final se comprueba, y si alguna letra se sale el programa se niega a escribir.

    pip install fonttools freetype-py
    herramientas/genlectura.py Literata.ttf   (la variable, de google/fonts, OFL)

Escribe firmware/nucleo/fuente_lectura.c con los cuatro tamaños.
"""
import sys, tempfile, os
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
import freetype as ft2

TAMANOS = [21, 24, 28, 32]
SIGNOS = sorted(set(list(range(32, 127)) + [c for c in range(0xA1, 0x100) if c != 0xAD] +
    [0x152, 0x153, 0x160, 0x161, 0x178, 0x17D, 0x17E] +
    [0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2020, 0x2022,
     0x2026, 0x2039, 0x203A, 0x20AC]))

# Con cuánta tinta (de 255) se enciende un píxel. 110 y no 128: a 1 bit los trazos
# finos se rompen antes de que los gruesos se empasten.
UMBRAL = 110

def glifo(cara, cp):
    cara.load_char(chr(cp), ft2.FT_LOAD_TARGET_LIGHT | ft2.FT_LOAD_FORCE_AUTOHINT)
    g = cara.glyph
    g.render(ft2.FT_RENDER_MODE_NORMAL)
    b = g.bitmap
    filas = [[v > UMBRAL for v in b.buffer[y * b.pitch:y * b.pitch + b.width]] for y in range(b.rows)]
    x0, y0 = g.bitmap_left, -g.bitmap_top
    while filas and not any(filas[0]): filas.pop(0); y0 += 1
    while filas and not any(filas[-1]): filas.pop()
    while filas and not any(f[0] for f in filas): filas = [f[1:] for f in filas]; x0 += 1
    while filas and not any(f[-1] for f in filas): filas = [f[:-1] for f in filas]
    if not filas: x0 = y0 = 0
    return filas, x0, y0, round(g.advance.x / 64)

def comprobar(px, gl):
    caja = {chr(cp): (y, y + h) for cp, w, h, x, y, a, off in gl}
    for que, letras, i in (("se apoyan", "abcdehiklmnorstuvxzABDEHIKLMNORSTUVXZ", 1),
                           ("altura de la x", "acemnorsuvxz", 0),
                           ("mayúsculas", "ABDEHIKLMNORSTUVXZ", 0)):
        alturas = {caja[c][i] for c in letras}
        if len(alturas) != 1:
            sys.exit(f"{px} px, {que}: no coinciden, { {c: caja[c][i] for c in letras} }")

def main():
    f = instantiateVariableFont(TTFont(sys.argv[1]), dict(opsz=12, wght=500))
    tmp = tempfile.NamedTemporaryFile(suffix=".ttf", delete=False); f.save(tmp.name)
    mapa = f.getBestCmap()
    o = ["// GENERADO POR herramientas/genlectura.py. No editar a mano.", "//",
         "// Procedencia: Literata (Google/TypeTogether), licencia OFL 1.1, peso 500 y",
         "// cuerpo óptico 12. El 500 y no el 400: a 1 bit los trazos finos del normal se",
         "// quedan en un píxel y se rompen.", "", '#include "fuente.h"', ""]
    for px in TAMANOS:
        cara = ft2.Face(tmp.name)
        cara.set_pixel_sizes(0, px)
        asc, desc = round(cara.size.ascender / 64), round(-cara.size.descender / 64)
        bits, gl = bytearray(), []
        for cp in SIGNOS:
            if cp not in mapa: sys.exit(f"falta U+{cp:04X}")
            filas, ox, oy, avance = glifo(cara, cp)
            w, h = (len(filas[0]) if filas else 0), len(filas)
            gl.append((cp, w, h, ox, oy, avance, len(bits)))
            for f in filas:
                fila = bytearray((w + 7) // 8)
                for x, v in enumerate(f):
                    if v: fila[x // 8] |= 0x80 >> (x % 8)
                bits += fila
        comprobar(px, gl)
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
