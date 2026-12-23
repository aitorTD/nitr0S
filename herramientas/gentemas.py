#!/usr/bin/env python3
"""gentemas — las letras de los TEMAS y la de los titulares de Noticias.

El tema de fábrica usa las de genfuente. Estas son las de los otros, con los mismos
signos que aquellas: con un signo de menos, un texto que se lee en un tema tendría un
hueco en otro.

    pip install fonttools freetype-py
    herramientas/gentemas.py <carpeta con las .ttf que nombra LETRAS>

Son las de github.com/google/fonts, menos Liberation Sans, que es la de
github.com/liberationfonts porque hace falta con sus instrucciones de encaje. Todas OFL. Escribe firmware/nucleo/fuente_temas.c.
"""
import os, sys, tempfile
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
import freetype as ft2

SIGNOS = sorted(set(list(range(32, 127)) + [ord(c) for c in
    "¡ª«°·º»¿ÁÉÍÑÓÚÜáéíñóúü—…€ÀÈÌÒÙàèìòùÇçÄËÏÖäëïöâêîôû–‘’“”"]))
CIFRAS = sorted(ord(c) for c in " 0123456789:-—%°")
# Las muy grandes llevan solo lo que dicen: los minutos del Pomodoro y el logotipo.
MINUTOS, MARCA = sorted(map(ord, "0123456789+")), sorted(map(ord, "nitr0S"))
# nombre, fichero, ejes, px, umbral, qué es. El umbral dice cómo se pasa a un bit: un número,
# ese gris; 0, sin suavizar (las de píxel); -1, lo que digan las instrucciones de la
# fuente, y -2, lo mismo a mitad de tamaño y cada punto doble, como en una pantalla de 1995.
LETRAS = [
    ("titular", "Literata.ttf", dict(opsz=24, wght=700), 27, 110, "los titulares de Noticias"),
    ("cabeza", "Literata.ttf", dict(opsz=36, wght=700), 32, 110, "el titular de la noticia abierta"),
    ("papel", "Literata.ttf", dict(opsz=16, wght=700), 23, 110, "tema Papel, los nombres"),
    ("papel_dato", "Literata.ttf", dict(opsz=12, wght=500), 18, 105, "tema Papel, los datos"),
    ("papel_texto", "Literata.ttf", dict(opsz=14, wght=450), 22, 105, "tema Papel, el texto"),
    ("limpia", "Inter.ttf", dict(opsz=20, wght=600), 22, 115, "tema Limpio, los nombres"),
    ("limpia_dato", "Inter.ttf", dict(opsz=14, wght=500), 17, 110, "tema Limpio, los datos"),
    ("limpia_texto", "Inter.ttf", dict(opsz=20, wght=450), 22, 110, "tema Limpio, el texto"),
    ("limpia_titulo", "Inter.ttf", dict(opsz=28, wght=650), 31, 115, "tema Limpio, los títulos grandes"),
    ("clasica_titulo", "Jersey10.ttf", None, 40, 0, "tema Clásico, los títulos grandes"),
    ("clasica", "Jersey10.ttf", None, 30, 0, "tema Clásico, los nombres"),
    ("clasica_dato", "Jersey15.ttf", None, 23, 0, "tema Clásico, los datos"),
    ("cupertino_reloj", "Inter.ttf", dict(opsz=32, wght=650), 76, 128, "tema Cupertino, la hora"),
    ("ventanas", "LiberationSans-Regular.ttf", None, 22, -2, "tema Windows 95, los nombres y el texto"),
    ("ventanas_titulo", "LiberationSans-Bold.ttf", None, 28, -2, "tema Windows 95, los títulos"),
    ("ventanas_dato", "LiberationSans-Bold.ttf", None, 16, -1, "tema Windows 95, los datos"),
    ("ventanas_reloj", "LiberationSans-Bold.ttf", None, 72, -2, "tema Windows 95, la hora"),
    ("hoguera", "AoboshiOne-Regular.ttf", None, 22, 110, "tema Outer Wilds, los nombres"),
    ("hoguera_titulo", "AoboshiOne-Regular.ttf", None, 31, 115, "tema Outer Wilds, los títulos grandes"),
    ("hoguera_dato", "SpaceMono-Regular.ttf", None, 17, 85, "tema Outer Wilds, los datos"),
    ("hoguera_texto", "SpaceMono-Regular.ttf", None, 21, 105, "tema Outer Wilds, el texto"),
    ("hoguera_reloj", "AoboshiOne-Regular.ttf", None, 70, 128, "tema Outer Wilds, la hora"),
    ("limpia_titular", "Inter.ttf", dict(opsz=28, wght=650), 26, 115, "temas Limpio y Cupertino, un titular sin leer"),
    ("limpia_leida", "Inter.ttf", dict(opsz=28, wght=400), 26, 105, "temas Limpio y Cupertino, un titular leído"),
    ("hoguera_titular", "AoboshiOne-Regular.ttf", None, 26, 112, "tema Outer Wilds, un titular"),
    ("limpia_contador", "Inter.ttf", dict(opsz=32, wght=600), 136, 128, "tema Limpio, los minutos"),
    ("papel_contador", "Literata.ttf", dict(opsz=72, wght=600), 140, 128, "tema Papel, los minutos"),
    ("clasica_contador", "Jersey10.ttf", None, 200, 0, "tema Clásico, los minutos"),
    ("cupertino_contador", "Inter.ttf", dict(opsz=32, wght=300), 140, 128, "tema Cupertino, los minutos"),
    ("ventanas_contador", "LiberationSans-Bold.ttf", None, 144, -2, "tema Windows 95, los minutos"),
    ("hoguera_contador", "AoboshiOne-Regular.ttf", None, 140, 128, "tema Outer Wilds, los minutos"),
    ("limpia_marca", "Inter.ttf", dict(opsz=32, wght=600), 84, 128, "temas Limpio y Cupertino, el logotipo"),
    ("papel_marca", "Literata.ttf", dict(opsz=72, wght=600), 92, 128, "tema Papel, el logotipo"),
    ("clasica_marca", "Jersey10.ttf", None, 100, 0, "tema Clásico, el logotipo"),
    ("ventanas_marca", "LiberationSans-Bold.ttf", None, 88, -2, "tema Windows 95, el logotipo"),
    ("hoguera_marca", "AoboshiOne-Regular.ttf", None, 80, 128, "tema Outer Wilds, el logotipo"),
]

def glifo(cara, cp, umbral):
    if umbral > 0:
        cara.load_char(chr(cp), ft2.FT_LOAD_TARGET_LIGHT | ft2.FT_LOAD_FORCE_AUTOHINT)
        cara.glyph.render(ft2.FT_RENDER_MODE_NORMAL)
    else:
        cara.load_char(chr(cp), ft2.FT_LOAD_RENDER | ft2.FT_LOAD_TARGET_MONO |
                       (0 if umbral else ft2.FT_LOAD_NO_HINTING))
    g, b = cara.glyph, cara.glyph.bitmap
    if umbral > 0:
        filas = [[v > umbral for v in b.buffer[y * b.pitch:y * b.pitch + b.width]] for y in range(b.rows)]
    else:
        filas = [[bool(b.buffer[y * b.pitch + x // 8] >> (7 - x % 8) & 1) for x in range(b.width)]
                 for y in range(b.rows)]
    x0, y0 = g.bitmap_left, -g.bitmap_top
    while filas and not any(filas[0]): filas.pop(0); y0 += 1
    while filas and not any(filas[-1]): filas.pop()
    while filas and not any(f[0] for f in filas): filas = [f[1:] for f in filas]; x0 += 1
    while filas and not any(f[-1] for f in filas): filas = [f[:-1] for f in filas]
    if not filas: x0 = y0 = 0
    avance = round(g.advance.x / 64)
    if umbral == -2:
        filas = [[v for v in f for _ in (0, 1)] for f in filas for _ in (0, 1)]
        return filas, 2 * x0, 2 * y0, 2 * avance
    return filas, x0, y0, avance

def tachar(filas, u):
    """El 0 del logotipo va tachado, y ninguna de estas fuentes lo trae: una raya de abajo a
    la izquierda a arriba a la derecha, solo por el hueco, en puntos de `u` píxeles."""
    h, w = len(filas), len(filas[0])
    t = max(u, w * 0.2)
    for y, f in enumerate(filas):
        dentro = [x for x, v in enumerate(f) if v]
        cy = (y // u + .5) * u
        for x in range(dentro[0], dentro[-1]):
            if abs((x // u + .5) * u - w * (1 - cy / h)) <= t / 2: f[x] = True

def main():
    o = ["// GENERADO POR herramientas/gentemas.py. No editar a mano.", "//",
         "// Procedencia: Literata, Inter, Jersey 10 y 15, Liberation Sans, Aoboshi One y Space Mono. OFL 1.1.", "",
         '#include "fuente.h"', ""]
    for nombre, fichero, ejes, px, umbral, que in LETRAS:
        f = TTFont(os.path.join(sys.argv[1], fichero))
        if ejes:
            hay = {a.axisTag: a for a in f["fvar"].axes}
            f = instantiateVariableFont(f, {k: min(max(v, hay[k].minValue), hay[k].maxValue)
                                            for k, v in ejes.items() if k in hay})
        tmp = tempfile.NamedTemporaryFile(suffix=".ttf", delete=False)
        f.save(tmp.name)
        mapa = f.getBestCmap()
        cara = ft2.Face(tmp.name)
        cara.set_pixel_sizes(0, px // 2 if umbral == -2 else px)
        bits, gl = bytearray(), []
        for cp in (CIFRAS if nombre.endswith("_reloj") else MINUTOS if nombre.endswith("_contador") else
                   MARCA if nombre.endswith("_marca") else SIGNOS):
            if cp not in mapa: sys.exit(f"{fichero}: falta U+{cp:04X}")
            filas, ox, oy, avance = glifo(cara, cp, umbral)
            if nombre.endswith("_marca") and cp == ord("0"): tachar(filas, {0: 10, -2: 2}.get(umbral, 1))
            w, h = (len(filas[0]) if filas else 0), len(filas)
            gl.append((cp, w, h, ox, oy, avance, len(bits)))
            for fl in filas:
                fila = bytearray((w + 7) // 8)
                for x, v in enumerate(fl):
                    if v: fila[x // 8] |= 0x80 >> (x % 8)
                bits += fila
        os.unlink(tmp.name)
        assert len(bits) < 65536
        # Lo que suben y bajan de verdad estas letras, no lo que reserva la fuente.
        asc = max(-g[4] for g in gl if chr(g[0]) in "ÁÉÑÜAbdl0")
        desc = max(g[4] + g[2] for g in gl if chr(g[0]) in "gjpqy0")
        n = f"n0_fuente_{nombre}"
        o += [f"// {que[0].upper() + que[1:]}: {fichero[:-4]}, {px} px.",
              f"static const uint8_t {n}_bits[] = {{"]
        o += ["    " + "".join(f"0x{b:02X}," for b in bits[i:i+16]) for i in range(0, len(bits), 16)]
        o += ["};", f"static const n0_glifo_t {n}_glifos[] = {{"]
        assert all(max(w, h, a, abs(x), abs(y)) < 128 for _, w, h, x, y, a, _ in gl), nombre
        o += [f"    {{0x{c:04X}, {w}, {h}, {x}, {y}, {a}, {off}}}," for c, w, h, x, y, a, off in gl]
        o += ["};", f"const n0_fuente_t {n} = {{", f'    .nombre = "{nombre}",',
              f"    .alto_linea = {asc + desc + 1},", f"    .ascenso = {asc},", f"    .n_glifos = {len(gl)},",
              f"    .glifos = {n}_glifos,", f"    .bits = {n}_bits,", "};", ""]
        print(nombre, px, "alto", asc + desc + 1, "ascenso", asc, "bytes", len(bits))
    aqui = os.path.dirname(os.path.abspath(__file__))
    open(os.path.join(aqui, "../firmware/nucleo/fuente_temas.c"), "w").write("\n".join(o))
main()
