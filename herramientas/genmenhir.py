#!/usr/bin/env python3
"""Lo que lleva dibujado el tema Menhir, en el aparato y en el panel.

    genmenhir.py [dibujos] [letras] [panel] [pinturas]

dibujos   firmware/nucleo/menhir_dibujos.h, las estampas de un bit
letras    firmware/nucleo/fuente_menhir.c
panel     servidor/internal/consola/letra/Cantera.woff2
pinturas  los cuadros del panel, en color, y lo que va en temas.css

Las piedras, la luna y la hierba están en menhir.py, y la letra, en cantera.py. Necesita Pillow
y fonttools.
"""
import hashlib, os, sys
from PIL import Image
from alhambra import a_color, a_un_bit
from genalhambra import png
from menhir import *

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# --- El aparato ----------------------------------------------------------------------------
# Lo claro que sale cada cosa a un bit, sin luz y con toda.
TINTA = {CIELO: (0, .8), MONTE: (0, .55), PRADO: (0, 1), ROCA: (-.38, .82), SURCO: (0, 1), TALLO: (-.45, 1.25), LUNA: (.3, 1), GENTE: (0, 1), VACIO: (0, 0), MUSGO: (0, .6)}

def apagado(W=240, H=400):
    c = Lienzo(W, H)
    cx = W // 2
    cielo(c, 300, (cx, 168, 46))
    monte(c, 268, 26, 5, .8)
    b = monte(c, 292, 10, 8, 1, PRADO, .55, 60)
    corro(c, cx, 290, .55)
    persona(c, cx + 2, 296, 1)
    monte(c, 330, 14, 21, .35, PRADO, .5, 70)
    hierba(c, lambda x: 330 + 6 * math.sin(x / 40), 14, 3, .9, 2)
    a = piedra(c, 22, 352, 74, 300, 31, 0, 1, 1, True, 420)
    d = piedra(c, W - 16, 356, 70, 262, 35, 0, 1, -1, True, 420)
    grabado(c, a, 26, 150, 17, 2, 1, 60)
    grabado(c, a, 14, 112, 7, 5, 1, 4)
    grabado(c, a, 40, 250, 9, 7, 1, 10)
    grabado(c, d, W - 22, 200, 15, 9, 1, 50)
    grabado(c, d, W - 14, 150, 7, 11, 1, 6)
    for s, y, h, k in ((4, 350, 26, 1), (6, 362, 34, .95)):
        for x in range(W):
            for j in range(round(y + 3 * math.sin(x / 30 + s)) - 2, H): c.p(x, j, VACIO, 0)
        hierba(c, lambda x: y + 3 * math.sin(x / 30 + s), h, s, k, 2)
    c.caja(0, 364, W, H, VACIO, 0)
    return c

def inicio(W=240, H=165, luna=34, e=.56):
    """La luna que sale detrás del corro. Abajo, el prado se queda en blanco, que es donde van las cosas.
    Arriba acaba en negro del todo, que es el de la cabecera."""
    c = Lienzo(W, H)
    if luna: cielo(c, H - 24, (158, H - 24 - round(luna * 1.06), luna), cuantas=.003, halo=2.6 if luna > 20 else 1.6, bruma=.3 if luna > 20 else 0)
    if luna > 20: monte(c, H - 30, 20, 5, .8)
    b = monte(c, H - 21, 8, 8, 1, PRADO, 1, 60)
    corro(c, 158, H - 20, e)
    persona(c, 62, b[62] + 3, 0)
    for x in range(W):
        for y in range(b[x] + 2, H):
            if c.m[y][x] == PRADO: c.p(x, y, LUNA, 1)
    for x in range(W):                                  # la hierba, en negro sobre lo blanco
        ola = .5 + .5 * math.sin(x / 13) * math.cos(x / 31)
        if azar(x, 5) > .25 + .35 * ola: continue
        y, h = b[x] + 7 + int(azar(x, 6) * 9), 3 + int(4 * ola * azar(x, 7) + 2 * azar(x, 8))
        for j in range(h): c.p(x + int((j / h) ** 1.6 * h * .8), y - j, GENTE, 0)
    return c

def pie(W=240, H=78):
    """Al pie de una lista: tres piedras en lo blanco, y la hierba que tumba el viento."""
    c = Lienzo(W, H)
    c.caja(0, 0, W, H, LUNA, 1)
    for cx, b, w, h, s, l in ((146, H - 7, 21, 50, 14, .02), (104, H - 5, 26, 66, 11, -.03), (184, H - 4, 25, 40, 16, -.05)):
        d = piedra(c, cx, b, w, h, s, l, 1, -1, False, 150)
        n = grabado(c, d, cx - 1, b - round(h * .62), max(4, round(w * .3)), s, 1, 8)
        for x, y in d:                                  # en papel, la piedra es clara y se cierra con un hilo
            if c.m[y][x] == ROCA: c.l[y][x] = min(1, c.l[y][x] * 1.1 + .3)
        for x, y in d:
            if any(q not in d for q in ((x - 1, y), (x + 1, y), (x, y - 1))): c.p(x, y, GENTE, 0)
        for q in n:
            if q in d: c.p(*q, GENTE, 0)
    persona(c, 66, H - 5, 0)
    for x in range(W):
        ola = .5 + .5 * math.sin(x / 13) * math.cos(x / 31)
        if azar(x, 5) > .5 + .4 * ola: continue
        h = 2 + int(7 * ola * azar(x, 7) + 4 * azar(x, 8))
        for j in range(h): c.p(x + int((j / h) ** 1.6 * h * .8), H - 1 - j, GENTE, 0)
    return c

def dibujos():
    papel = dict(TINTA)
    papel[ROCA] = (0, 1.05)
    D = {"apagado": (apagado(), TINTA, 255), "inicio": (inicio(), TINTA, 255), "bajo": (inicio(240, 74, 16, .4), TINTA, 255), "loma": (inicio(240, 42, 0, .34), TINTA, 255), "pie": (pie(), papel, 0)}
    o = ["// GENERADO POR herramientas/genmenhir.py. Dibujos propios: aquí no hay nada de nadie.", "#include <stdint.h>",
         "// Cada punto de estos son dos por dos en la pantalla.",
         "typedef struct { int16_t w, h; const uint8_t *bits; } n0_menhir_estampa_t;"]
    for n, (c, tono, tinta) in D.items():
        im = a_un_bit(c, tono)
        (w, h), d, b = im.size, im.tobytes(), bytearray()
        for y in range(h):
            q = bytearray((w + 7) // 8)
            for x in range(w):
                if d[y * w + x] == tinta: q[x // 8] |= 0x80 >> (x % 8)
            b += q
        o += [f"static const uint8_t {n}_bits[] = {{"] + ["    " + "".join(f"0x{v:02X}," for v in b[i:i + 24]) for i in range(0, len(b), 24)]
        o += ["};", f"static const n0_menhir_estampa_t E_{n} = {{{w}, {h}, {n}_bits}};"]
    open(f"{RAIZ}/firmware/nucleo/menhir_dibujos.h", "w").write("\n".join(o) + "\n")

# --- La letra --------------------------------------------------------------------------------
def letras():
    import cantera, letras as g
    o = ["// GENERADO POR herramientas/genmenhir.py. No editar a mano.", "//",
         "// Procedencia: Space Grotesk, tallada por cantera.py. OFL 1.1.", "", '#include "fuente.h"', ""]
    for n, cuales, px, peso, umbral in (("titulo", g.SIGNOS, 32, 700, 118), ("reloj", g.CIFRAS, 84, 700, 128), ("contador", g.MINUTOS, 146, 700, 128)):
        L, bits, gl, k = cantera.Letra(peso), bytearray(), [], 8
        for cp in cuales:
            im, a = L.pintar(chr(cp), px * k / 1000)
            im = im.resize((max(1, round(im.width / k)), round(im.height / k)), Image.BOX)
            filas, ox, oy = g.recortar(g.filas_de(im, umbral), -round(.06 * px), -round(1.1 * px))
            w, h = (len(filas[0]) if filas else 0), len(filas)
            gl.append((cp, w, h, ox, oy, round(a * px / 1000), len(bits)))
            for fl in filas:
                q = bytearray((w + 7) // 8)
                for x, v in enumerate(fl):
                    if v: q[x // 8] |= 0x80 >> (x % 8)
                bits += q
        assert len(bits) < 65536 and all(max(w, h, a, abs(x), abs(y)) < 128 for _, w, h, x, y, a, _ in gl), n
        asc = max(-q[4] for q in gl if chr(q[0]) in "ÁÉÑÜAbdl0")
        desc = max(q[4] + q[2] for q in gl if chr(q[0]) in "gjpqyQ0")
        c = f"n0_fuente_menhir_{n}"
        o += [f"static const uint8_t {c}_bits[] = {{"] + g.hexa(bits) + ["};", f"static const n0_glifo_t {c}_glifos[] = {{"]
        o += [f"    {{0x{q:04X}, {w}, {h}, {x}, {y}, {a}, {off}}}," for q, w, h, x, y, a, off in gl]
        o += ["};", f'const n0_fuente_t {c} = {{"menhir_{n}", {asc + desc + 1}, {asc}, {len(gl)}, {c}_glifos, {c}_bits}};', ""]
        print(c, "alto", asc + desc + 1, "ascenso", asc, "bytes", len(bits))
    open(f"{RAIZ}/firmware/nucleo/fuente_menhir.c", "w").write("\n".join(o))

def letra_del_panel():
    import cantera, letras as g
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    L, gl, av, mapa = cantera.Letra(700), {}, {}, {}
    for cp in g.SIGNOS:
        n, pen = f"u{cp:04X}", TTGlyphPen(None)
        cs, a = L.cortes(chr(cp))
        for c in cs:
            pen.moveTo(tuple(map(round, c[0])))
            for p in c[1:]: pen.lineTo(tuple(map(round, p)))
            pen.closePath()
        gl[n], av[n], mapa[cp] = pen.glyph(), round(a), n
    gl[".notdef"], av[".notdef"] = TTGlyphPen(None).glyph(), 400
    f = FontBuilder(1000, isTTF=True)
    f.setupGlyphOrder([".notdef"] + list(mapa.values()))
    f.setupCharacterMap(mapa)
    f.setupGlyf(gl)
    f.setupHorizontalMetrics({n: (av[n], gl[n].xMin if gl[n].numberOfContours else 0) for n in av})
    f.setupHorizontalHeader(ascent=984, descent=-292)
    f.setupNameTable({"familyName": "Cantera", "styleName": "Regular", "copyright": "Derivada de Space Grotesk, Copyright 2020 The Space Grotesk Project Authors",
                      "licenseDescription": "SIL Open Font License 1.1", "licenseInfoURL": "https://openfontlicense.org"})
    f.setupOS2(sTypoAscender=984, sTypoDescender=-292, usWinAscent=984, usWinDescent=292, sCapHeight=700, sxHeight=486)
    f.setupPost()
    f.font.flavor = "woff2"
    q = f"{RAIZ}/servidor/internal/consola/letra/Cantera.woff2"
    f.save(q)
    print("Cantera.woff2", os.path.getsize(q))

# --- El panel --------------------------------------------------------------------------------
# De día, la mañana con niebla en el prado; de noche, el liquen de los surcos da luz.
DIA = {CIELO: "#b7cbc6 #cbdad2 #dde7dc #edf2e6 #fafbec", MONTE: "#8aa59b #a3b9ab #bccdbd", PRADO: "#3c5a3b #5e7f49 #88a05a #b4bf74",
       ROCA: "#222a2b #3a4544 #5b6864 #87938a #bcc4b4", SURCO: "#c9e35c #effaa8", TALLO: "#39573a #64843f #a0b456 #d9dd93",
       LUNA: "#f3f0cf #fbf8dc #fffdf0", GENTE: "#1b2224 #1b2224", VACIO: "#000000 #000000", MUSGO: "#36502f #668238 #a0b14c"}
NOCHE = {CIELO: "#070d15 #0c1922 #142a30 #244641 #456f5c", MONTE: "#080f14 #0e1b1f #182d2d", PRADO: "#060b0d #0d1c1a #19342c #335644",
         ROCA: "#04070a #0c1316 #1a2629 #33454a #6b827d", SURCO: "#c3e64a #efffa6", TALLO: "#070d0e #13281f #2c4d36 #638758",
         LUNA: "#a9bca6 #d6e1c6 #f8fbe6", GENTE: "#030507 #030507", VACIO: "#000000 #000000", MUSGO: "#0b1510 #1c3120 #365231"}
ANCHO = 132  # el de la columna de las páginas, a dos puntos de pantalla cada uno

def en_color(c, noche, candela=1.0): return a_color(c, NOCHE if noche else DIA, "#b9e23c", "#17303a" if noche else "#e4ebe4", candela if noche else .35 * candela)

def pared(noche):
    """La columna es una piedra hincada: el canto de la derecha es el suyo, y por la izquierda baja un
    surco al que van dando las páginas."""
    W, H = ANCHO, 1100
    c = Lienzo(W, H)
    for y in range(H):
        fin = W - 7 + round(2.6 * ruido(y / 34, 3) + 1.2 * ruido(y / 7, 5)) - max(0, 22 - y) ** 2 // 12
        for x in range(W):
            if x > fin: c.p(x, y, VACIO, 0); continue
            tono, junta = lasca(x, y, 7, 27)
            l = .27 + tono * .1 + .05 * mancha(x / 5, y / 5, 4)
            if junta < .8: l -= .12
            if y < 3: l += .3
            if x > fin - 2: l = .95 if noche else 1
            elif x > fin - 9 + 4 * tono: l += .24
            c.p(x, y, ROCA, l)
    for y in range(66, H):                               # el surco
        x = 8 + (y % 97 < 2) - (y % 61 < 3)
        c.p(x, y, ROCA, 0); c.p(x + 1, y, ROCA, .02); c.p(x + 2, y, ROCA, .52)
    return c

def matas(noche):
    """La hierba que crece al pie de la columna."""
    c = Lienzo(ANCHO, 46)
    for s, y, h, k in ((3, 40, 24, .55), (5, 45, 30, .85)): hierba(c, lambda x: y, h, s, k, 1, x0=-6, x1=ANCHO)
    return c, {(x, y) for y in range(46) for x in range(ANCHO) if c.m[y][x] == TALLO}

def loma(noche):
    """El prado, al fondo de las páginas, sin cielo: el cielo es la página."""
    W, H = 640, 104
    c = Lienzo(W, H)
    c.caja(0, 0, W, H, VACIO, 0)
    monte(c, H - 38, 46, 12, 1.5 if noche else .9, paso=70)
    for y in range(H):
        for x in range(W):
            if c.m[y][x] == MONTE: c.n[y][x] = max(0, .75 - (H - 30 - y) / 60) * (.5 if noche else .9)
    monte(c, H - 28, 26, 31, 1.3 if noche else .8, PRADO, .5, 90)
    b = monte(c, H - 14, 14, 23, 1, PRADO, .75, 80)
    corro(c, 446, b[446] + 3, .62, 1, .9)
    persona(c, 360, b[360] + 2, 0)
    hierba(c, lambda x: b[x % W] + 5, 8, 4, .75, 1)
    hierba(c, lambda x: H - 2, 13, 8, .95, 1)
    return c

FRENTE = 74  # lo que ocupa la hierba de delante en la entrada
def prado(noche, paso=0):
    """La entrada: la luna —o el sol— que sale por el corro, entre dos piedras grabadas."""
    W, H = 1040, 375
    c, cx = Lienzo(W, H), W // 2
    cielo(c, 262, (cx, 150, 50), 4, .003 if noche else 0, 3.4, .5)
    monte(c, 232, 60, 12, .8, paso=90)
    for y in range(H):
        for x in range(W):
            if c.m[y][x] == MONTE: c.n[y][x] = max(0, min(.8, (y - 180) / 80))
    monte(c, 256, 34, 31, .7, PRADO, .45, 110)
    b = monte(c, 276, 16, 23, 1, PRADO, .7, 80)
    corro(c, cx, 278, .74, 1, .9)
    persona(c, cx + 3, 284, 0)
    hierba(c, lambda x: b[x % W] + 8, 9, 4, .7, 2)
    for y0, h, s in ((300, 14, 6), (318, 20, 7)): hierba(c, lambda x: y0 + 4 * math.sin(x / 50 + s), h, s, .85, 1)
    a = piedra(c, cx - 176, 352, 84, 300, 31, 0, 1, 1, True, 420)
    d = piedra(c, cx + 178, 356, 80, 250, 35, 0, 1, -1, True, 420)
    for q, x, y, r, s, cola in ((a, cx - 172, 150, 18, 2, 60), (a, cx - 184, 112, 7, 5, 4), (a, cx - 160, 250, 9, 7, 10), (d, cx + 172, 208, 16, 9, 50), (d, cx + 180, 158, 7, 11, 6)):
        grabado(c, q, x, y, r, s, 1, cola, 1)
    return c

def frente(noche, onda):
    """La hierba de delante, aparte, que es la que se mueve."""
    W = 1040
    c = Lienzo(W, FRENTE)
    for s, y, h, k in ((9, FRENTE - 26, 30, .8), (4, FRENTE - 12, 36, .6), (6, FRENTE, 40, .4)):
        for x in range(W):
            for j in range(round(y + 3 * math.sin(x / 30 + s)), FRENTE): c.p(x, j, TALLO, .04)
        hierba(c, lambda x: y + 3 * math.sin(x / 30 + s), h, s, k, 1, onda=onda)
    return c

def de(noche):
    n, o = "noche" if noche else "dia", {}
    c = pared(noche)
    o[f"pared-{n}"] = png(en_color(c, noche), lambda x, y: c.m[y][x] != VACIO)
    c, hay = matas(noche)
    o[f"matas-{n}"] = png(en_color(c, noche), lambda x, y: (x, y) in hay)
    c = loma(noche)
    o[f"loma-{n}"] = png(en_color(c, noche), lambda x, y: c.m[y][x] != VACIO)
    c = prado(noche)
    if noche:                                            # la luz de los surcos, aparte, que va y viene
        alta, baja = en_color(c, True), en_color(c, True, .45)
        a, b = alta.load(), baja.load()
        o["prado-noche"], o["liquen"] = png(baja), png(alta, lambda x, y: a[x, y] != b[x, y])
    else: o["prado-dia"] = png(en_color(c, False))
    # Cuatro pasos del viento, uno encima de otro.
    tira, hay = Image.new("RGB", (1040, FRENTE * 4)), set()
    for k in range(4):
        c = frente(noche, .55 * math.sin(k * math.pi / 2))
        tira.paste(en_color(c, noche), (0, FRENTE * k))
        hay |= {(x, y + FRENTE * k) for y in range(FRENTE) for x in range(1040) if c.m[y][x] == TALLO}
    o[f"viento-{n}"] = png(tira, lambda x, y: (x, y) in hay)
    return o

def pinturas():
    """Cada cuadro en su fichero, con su resumen en la dirección: ver genalhambra.py."""
    from multiprocessing import Pool
    d, V = f"{RAIZ}/servidor/internal/consola/estatico", {}
    with Pool(2) as p: juntos = p.map(de, (False, True))
    for n, b in [q for o in juntos for q in o.items()]:
        open(f"{d}/menhir-{n}.png", "wb").write(b)
        V[n] = f"url(/estatico/menhir-{n}.png?v={hashlib.sha256(b).hexdigest()[:8]})"
        print(f"menhir-{n}.png", len(b))
    t = open(f"{d}/temas.css").read()
    a, b = "  /* <menhir>: lo escribe herramientas/genmenhir.py */\n", "  /* </menhir> */"
    if a not in t: return
    i, j = t.index(a) + len(a), t.index(b)
    open(f"{d}/temas.css", "w").write(t[:i] + "".join(f"  --{'liquen-luz' if n == 'liquen' else n}: {v};\n" for n, v in V.items()) + t[j:])

if __name__ == "__main__":
    que = sys.argv[1:] or ["dibujos", "letras", "panel", "pinturas"]
    for n, hace in (("dibujos", dibujos), ("letras", letras), ("panel", letra_del_panel), ("pinturas", pinturas)):
        if n in que: hace()
