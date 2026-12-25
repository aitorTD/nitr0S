#!/usr/bin/env python3
"""genaviso — la letra grande de la alarma de un recordatorio, una por familia.

Lo que hay que hacer se lee desde el otro lado de la habitación, así que va a casi cincuenta
puntos. Salen de las mismas letras que sirve el panel, menos Liberation Sans, que hay que darla:

    pip install fonttools brotli Pillow
    herramientas/genaviso.py <LiberationSans-Bold.ttf>

Escribe firmware/nucleo/fuente_aviso.c.
"""
import os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import calamo, cantera, letras as g
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from PIL import Image, ImageDraw, ImageFont

RAIZ = cantera.RAIZ
PANEL = f"{RAIZ}/servidor/internal/consola/letra/"
# nombre, fichero, ejes, px, umbral (0, sin suavizar), qué temas
LETRAS = [
    ("fuerte", PANEL + "SpaceGrotesk.woff2", dict(wght=700), 47, 118, "nitr0S"),
    ("limpia", PANEL + "Inter.woff2", dict(opsz=32, wght=650), 45, 118, "Limpio, Cupertino, Abisal y Vinilo"),
    ("papel", PANEL + "Literata.woff2", dict(opsz=48, wght=700), 48, 115, "Papel"),
    ("clasica", PANEL + "Jersey15.woff2", None, 60, 0, "Clásico"),
    ("ventanas", None, None, 42, 118, "Windows 95"),
    ("hoguera", PANEL + "AoboshiOne.woff2", None, 43, 118, "Outer Wilds"),
]
MARGEN = 40
# Las del español y poco más: a este tamaño cada signo son cien bytes. Las demás letras con
# acento salen sin él, y las comillas tipográficas, rectas (fuente.c, `parecido`).
SIGNOS = [c for c in g.SIGNOS if c < 127 or chr(c) in "¡ª«°·º»¿ÁÉÍÑÓÚÜáéíñóúüÇç—…€"]


def prensar(filas, w):
    """De cada fila solo los bytes que cambian respecto a la de arriba, y delante, cuáles son."""
    antes, sale = bytes((w + 7) // 8), bytearray()
    for fl in filas:
        q = bytearray(len(antes))
        for x, v in enumerate(fl):
            if v: q[x // 8] |= 0x80 >> (x % 8)
        d = [a ^ b for a, b in zip(q, antes)]
        sale.append(sum(0x80 >> i for i, x in enumerate(d) if x))
        sale += bytes(x for x in d if x)
        antes = bytes(q)
    return sale


def de_fuente(ruta, ejes, px, umbral):
    f = TTFont(ruta)
    f.flavor = None
    if ejes and "fvar" in f:
        hay = {a.axisTag: a for a in f["fvar"].axes}
        f = instantiateVariableFont(f, {k: min(max(v, hay[k].minValue), hay[k].maxValue) for k, v in ejes.items() if k in hay})
    tmp = tempfile.NamedTemporaryFile(suffix=".ttf", delete=False)
    f.save(tmp.name)
    pil, mapa = ImageFont.truetype(tmp.name, px), f.getBestCmap()
    os.unlink(tmp.name)
    for cp in SIGNOS:
        if cp not in mapa: sys.exit(f"{ruta}: falta U+{cp:04X}")
        im = Image.new("L" if umbral else "1", (px * 2 + 2 * MARGEN, px * 2 + 2 * MARGEN))
        d = ImageDraw.Draw(im)
        if not umbral: d.fontmode = "1"
        d.text((MARGEN, MARGEN + px), chr(cp), font=pil, fill=255, anchor="ls")
        yield cp, im.convert("L"), MARGEN, MARGEN + px, round(pil.getlength(chr(cp))), umbral or 127


def de_calamo(alto):
    k, e = 8, alto / 100
    for cp in SIGNOS:
        im, av = calamo.pintar(chr(cp), k, 17)
        im = im.resize((max(1, round(im.width * e / k)), round(im.height * e / k)), Image.BOX)
        yield cp, im, round(8 * e), round(36 * e) + alto, round((av + 5) * e), 112


def de_cantera(px):
    L, k = cantera.Letra(700), 8
    for cp in SIGNOS:
        im, a = L.pintar(chr(cp), px * k / 1000)
        im = im.resize((max(1, round(im.width / k)), round(im.height / k)), Image.BOX)
        yield cp, im, round(.06 * px), round(1.1 * px), round(a * px / 1000), 118


def escribir(o, nombre, glifos, que):
    bits, gl = bytearray(), []
    for cp, im, x0, y0, avance, umbral in glifos:
        filas, ox, oy = g.recortar(g.filas_de(im, umbral), -x0, -y0)
        w, h = (len(filas[0]) if filas else 0), len(filas)
        gl.append((cp, w, h, ox, oy, avance, len(bits)))
        assert w <= 64
        bits += prensar(filas, w)
    assert len(bits) < 65536 and all(max(w, h, a, abs(x), abs(y)) < 128 for _, w, h, x, y, a, _ in gl), nombre
    asc = max(-q[4] for q in gl if chr(q[0]) in "ÁÉÑÜAbdl0")
    desc = max(q[4] + q[2] for q in gl if chr(q[0]) in "gjpqy0")
    c = f"n0_fuente_aviso_{nombre}"
    o += [f"// {que}.", f"static const uint8_t {c}_bits[] = {{"] + g.hexa(bits) + ["};", f"static const n0_glifo_t {c}_glifos[] = {{"]
    o += [f"    {{0x{q:04X}, {w}, {h}, {x}, {y}, {a}, {off}}}," for q, w, h, x, y, a, off in gl]
    o += ["};", f'const n0_fuente_t {c} = {{"*aviso_{nombre}", {asc + desc + 1}, {asc}, {len(gl)}, {c}_glifos, {c}_bits}};', ""]
    print(c, "alto", asc + desc + 1, "ascenso", asc, "bytes", len(bits))


def main():
    o = ["// GENERADO POR herramientas/genaviso.py. No editar a mano.", "//",
         "// Procedencia: Space Grotesk, Inter, Literata, Jersey 15, Liberation Sans y Aoboshi One, OFL 1.1;",
         "// el cálamo de Alhambra (dibujo propio) y Cantera (Space Grotesk tallada, OFL 1.1).", "//",
         "// Van prensadas: ver n0_fuente_t.", "", '#include "fuente.h"', ""]
    for nombre, ruta, ejes, px, umbral, que in LETRAS:
        escribir(o, nombre, de_fuente(ruta or sys.argv[1], ejes, px, umbral), que)
    escribir(o, "calamo", de_calamo(38), "Alhambra")
    escribir(o, "cantera", de_cantera(43), "Menhir")
    open(f"{RAIZ}/firmware/nucleo/fuente_aviso.c", "w").write("\n".join(o))


main()
