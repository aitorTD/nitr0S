#!/usr/bin/env python3
"""genmylo — las letras y los dibujos del tema Mylo Xyloto, para el aparato y para el panel.

    pip install fonttools pillow brotli
    herramientas/genmylo.py [letras] [dibujos] [panel] [pinturas]     (sin nada, todo)

Todo lo pintado es dibujo propio y sale de aquí: el alfabeto de brocha (brocha.py), el
estadio, el público y el confeti. De nadie más es solo Familjen Grotesk, OFL, que es la letra
de lo que se lee y ya está en web/publico/letra.

Escribe firmware/nucleo/fuente_mylo.c, firmware/nucleo/muro_dibujos.h y
servidor/internal/consola/letra/Brocha.woff2, lo pintado de estatico/temas.css y estatico/mylo-*.
"""
import hashlib, io, math, os, random, sys
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
import brocha

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SIGNOS = sorted(set(list(range(32, 127)) + [ord(c) for c in
    "¡ª«°·º»¿ÁÉÍÑÓÚÜáéíñóúü—…€ÀÈÌÒÙàèìòùÇçÄËÏÖäëïöâêîôû–‘’“”"]))
CIFRAS = sorted(ord(c) for c in " 0123456789:-—%°")
MINUTOS = sorted(map(ord, "0123456789+"))


# --- Las letras del aparato ---------------------------------------------------------
def recortar(filas, x0, y0):
    while filas and not any(filas[0]): filas.pop(0); y0 += 1
    while filas and not any(filas[-1]): filas.pop()
    while filas and not any(f[0] for f in filas): filas = [f[1:] for f in filas]; x0 += 1
    while filas and not any(f[-1] for f in filas): filas = [f[:-1] for f in filas]
    return (filas, x0, y0) if filas else ([], 0, 0)

def filas_de(im, umbral):
    w, h = im.size
    d = im.tobytes()
    return [[v > umbral for v in d[y * w:(y + 1) * w]] for y in range(h)]

def de_brocha(cp, alto, seca, umbral, sep):
    k, e = 8, alto / 100
    im, avance = brocha.pintar(chr(cp), k, seca)
    im = im.resize((max(1, round(im.width * e / k)), round(im.height * e / k)), Image.BOX)
    f, x, y = recortar(filas_de(im, umbral), -round(8 * e), -round(36 * e) - alto)
    return f, x, y, round((avance + sep) * e)

def de_familjen(cp, letra, umbral):
    c = chr(cp)
    im = Image.new("L", (80, 90), 0)
    ImageDraw.Draw(im).text((20, 50), c, 255, letra, anchor="ls")
    f, x, y = recortar(filas_de(im, umbral), -20, -50)
    if c in "ij":  # a este tamaño el punto cae torcido y parece una tilde: se pone sobre el palo
        sin = next(i for i, fl in enumerate(f) if not any(fl))
        palo = f[sin + 1]
        for i in range(sin): f[i] = list(palo)
    return f, x, y, round(letra.getlength(c))

def familjen(px, peso):
    f = TTFont(f"{RAIZ}/web/publico/letra/FamiljenGrotesk.woff2")
    f.flavor = None
    b = io.BytesIO()
    f.save(b); b.seek(0)
    letra = ImageFont.truetype(b, px)
    letra.set_variation_by_axes([peso])
    return letra

def hexa(b): return ["    " + "".join(f"0x{v:02X}," for v in b[i:i + 24]) for i in range(0, len(b), 24)]

def letras():
    o = ["// GENERADO POR herramientas/genmylo.py. No editar a mano.", "//",
         "// Las de brocha son dibujo propio (brocha.py). Las demás, Familjen Grotesk, OFL 1.1.", "", '#include "fuente.h"', ""]
    P = [("titulo", SIGNOS, lambda c: de_brocha(c, 25, .35, 118, 5)), ("reloj", CIFRAS, lambda c: de_brocha(c, 74, 1, 128, 2)),
         ("contador", MINUTOS, lambda c: de_brocha(c, 118, 1, 128, 1))]
    for n, px, peso, um in (("", 22, 660, 112), ("texto", 22, 500, 105), ("dato", 18, 620, 108), ("titular", 27, 700, 115), ("leida", 27, 480, 105)):
        P.append((n, SIGNOS, lambda c, l=familjen(px, peso), u=um: de_familjen(c, l, u)))
    for n, cuales, pinta in P:
        bits, gl = bytearray(), []
        for cp in cuales:
            filas, ox, oy, av = pinta(cp)
            w, h = (len(filas[0]) if filas else 0), len(filas)
            gl.append((cp, w, h, ox, oy, av, len(bits)))
            for fl in filas:
                fila = bytearray((w + 7) // 8)
                for x, v in enumerate(fl):
                    if v: fila[x // 8] |= 0x80 >> (x % 8)
                bits += fila
        assert len(bits) < 65536, n
        assert all(max(w, h, a, abs(x), abs(y)) < 128 for _, w, h, x, y, a, _ in gl), n
        asc = max(-g[4] for g in gl if chr(g[0]) in "ÁÉÑÜAbdl0")
        desc = max(g[4] + g[2] for g in gl if chr(g[0]) in "gjpqyQ0")
        c = "n0_fuente_mylo" + ("_" + n if n else "")
        o += [f"static const uint8_t {c}_bits[] = {{"] + hexa(bits) + ["};", f"static const n0_glifo_t {c}_glifos[] = {{"]
        o += [f"    {{0x{q:04X}, {w}, {h}, {x}, {y}, {a}, {off}}}," for q, w, h, x, y, a, off in gl]
        o += ["};", f'const n0_fuente_t {c} = {{"mylo{"_" + n if n else ""}", {asc + desc + 1}, {asc}, {len(gl)}, {c}_glifos, {c}_bits}};', ""]
        print(c, "alto", asc + desc + 1, "ascenso", asc, "bytes", len(bits))
    open(f"{RAIZ}/firmware/nucleo/fuente_mylo.c", "w").write("\n".join(o))


# --- Los dibujos --------------------------------------------------------------------
K = 4  # se dibuja a cuatro veces su tamaño

def figura(d, cx, suelo, alto, tinta):
    """Alguien de espaldas con los brazos abiertos. Mide `alto` de los pies a la cabeza."""
    u = alto / 100
    p = lambda x, y: (cx + x * u, suelo - y * u)
    def trazo(g, *q):
        d.line([p(*a) for a in q], fill=tinta, width=max(1, round(g * u)), joint="curve")
        for a in (q[0], q[-1]):
            x, y = p(*a); r = g * u / 2
            d.ellipse((x - r, y - r, x + r, y + r), fill=tinta)
    x, y = p(0, 91); r = 8.5 * u
    d.ellipse((x - r, y - r * 1.1, x + r, y + r * 1.1), fill=tinta)
    trazo(6, (0, 84), (0, 76))
    d.polygon([p(-14, 77), p(14, 77), p(11, 44), p(-11, 44)], fill=tinta)
    trazo(8, (-12, 74), (-30, 80), (-47, 92))
    trazo(8, (12, 74), (30, 80), (47, 92))
    trazo(10, (-6, 47), (-9, 24), (-11, 3))
    trazo(10, (6, 47), (9, 24), (11, 3))

# El muro a un bit. Cada color de la pared es aquí una manera de llevar la pintura: la brocha
# llena, la que va a medias, la casi seca, el espray, la plantilla de puntos y el blanco.
def desplaza(q, u):
    """La curva `q`, corrida `u` hacia un lado."""
    o = []
    for j in range(len(q)):
        (x0, y0), (x1, y1) = q[max(j - 1, 0)], q[min(j + 1, len(q) - 1)]
        h = math.hypot(x1 - x0, y1 - y0) or 1
        o.append((q[j][0] - (y1 - y0) / h * u, q[j][1] + (x1 - x0) / h * u))
    return o

def cerdas(d, q, ancho, rng, paso, grueso, corte):
    """Rayas a lo largo de la pasada. `corte`, cuánto se interrumpen."""
    n = max(1, int(ancho / paso))
    for c in range(n + 1):
        f = desplaza(q, (c / n - .5) * ancho * .97 + rng.uniform(-.25, .25) * paso)
        i = rng.randint(0, 3)
        while i < len(f) - 2:
            j = min(len(f) - 1, i + int(rng.uniform(.25, 1.2) * len(f) * (1 - corte)) + 3)
            d.line([(x * K, y * K) for x, y in f[i:j]], fill=255, width=max(1, int(grueso * rng.uniform(.75, 1.25) * K)), joint="curve")
            i = j + rng.randint(1, 3 + int(corte * 14))

def baja(im, umbral=127): return im.resize((im.width // K, im.height // K), Image.BOX).point(lambda v: 255 if v > umbral else 0)
def engorda(im, n): return im.filter(ImageFilter.MaxFilter(2 * n + 1))

def pinta(im, rng, como, ancho, seca, chorros, *pts):
    """Una pasada encima de lo que haya. Alrededor deja un hilo de pared, que es lo que separa
    una pintura de otra cuando no hay colores."""
    W, H = im.size
    q = brocha.curva(pts, 2)
    m = Image.new("L", (W * K, H * K), 0)
    brocha.pasada(ImageDraw.Draw(m), q, ancho, K, rng, seca)
    for _ in range(chorros):
        x, y = q[rng.randint(len(q) // 8, len(q) * 4 // 5)]
        g, l = rng.choice((3, 4, 5)), ancho * .4 + rng.uniform(16, 74)
        d = ImageDraw.Draw(m)
        d.rectangle(((x - g / 2) * K, y * K, (x + g / 2) * K, (y + l) * K), fill=255)
        d.ellipse(((x - g * .85) * K, (y + l - g) * K, (x + g * .85) * K, (y + l + g) * K), fill=255)
    m = baja(m)
    im.paste(0, (0, 0), engorda(m, 2))
    f = Image.new("L", (W * K, H * K), 0)
    d = ImageDraw.Draw(f)
    if como == "llena" and ancho < 20: t = m
    elif como == "llena":
        cerdas(d, q, ancho, rng, 11, 1.1, .75)
        t = ImageChops.invert(baja(f))
    elif como == "media": cerdas(d, q, ancho, rng, 4.6, 2.5, .12); t = baja(f)
    elif como == "seca": cerdas(d, q, ancho, rng, 5.6, 1.15, .35); t = baja(f, 105)
    else:
        t = Image.new("L", (W, H), 0)
        p = t.load()
        for y in range(H):
            for x in range(W):
                if como == "espray": p[x, y] = 255 if rng.random() < .30 else 0
                elif como == "puntos":
                    yy = y // 4
                    p[x, y] = 255 if (x + 4 * (yy % 2)) % 8 < 3 and y % 4 < 3 else 0
    borde = ImageChops.subtract(m, ImageChops.invert(engorda(ImageChops.invert(m), 1)))
    if como in ("blanca", "seca", "puntos", "espray"): t = ImageChops.lighter(t, borde)
    if como == "blanca": t = ImageChops.lighter(t, ImageChops.subtract(m, ImageChops.invert(engorda(ImageChops.invert(m), 2))))
    im.paste(t, (0, 0), m)

def salpica(im, rng, n, y0, y1):
    d = ImageDraw.Draw(im)
    for _ in range(n):
        x, y = rng.uniform(0, im.width), rng.uniform(y0, y1)
        for _ in range(rng.randint(2, 6)):
            r = rng.choice((.6, .9, 1.4, 2.2, 3.1))
            a, b = x + rng.gauss(0, 13), y + rng.gauss(0, 13)
            d.ellipse((a - r - 1, b - r - 1, a + r + 1, b + r + 1), fill=0)
            d.ellipse((a - r, b - r, a + r, b + r), fill=255)

def zigzag(x0, y0, w, h, n, ladeo=0):
    """La brocha que va y viene."""
    return [(x0 + (w if i % 2 else 0) + ladeo * i, y0 + h * i / n) for i in range(n + 1)]

def corazon(cx, cy, r, gira=0):
    q = []
    for i in range(27):
        a = math.pi * 2 * i / 26
        x, y = 16 * math.sin(a) ** 3, -(13 * math.cos(a) - 5 * math.cos(2 * a) - 2 * math.cos(3 * a) - math.cos(4 * a))
        x, y = x * r / 16, y * r / 16
        q.append((cx + x * math.cos(gira) - y * math.sin(gira), cy + x * math.sin(gira) + y * math.cos(gira)))
    return q

def estrella(cx, cy, r, gira=0):
    """De cinco puntas y de un solo trazo."""
    q = [(cx + r * math.sin(gira + i * math.pi * .8), cy - r * math.cos(gira + i * math.pi * .8)) for i in range(6)]
    return [(a[0] + (b[0] - a[0]) * t / 6, a[1] + (b[1] - a[1]) * t / 6) for a, b in zip(q, q[1:]) for t in range(6)] + [q[-1]]

def mural(W, H, sem, pasadas, gotas=0, donde=None):
    im, rng = Image.new("L", (W, H), 0), random.Random(sem)
    for q in pasadas: pinta(im, rng, *q)
    if gotas: salpica(im, rng, gotas, *(donde or (0, H)))
    return im

def murales():
    # Trazos cruzados, en diagonal y en arco, con las puntas secas: si van todos a una, es un mar.
    entero = [
        ("espray", 190, 2, 0, (60, 60), (240, 150), (420, 60)),
        ("espray", 200, 2, 0, (30, 700), (240, 640), (450, 730)),
        ("media", 118, 7, 0, (-50, 190), (110, 90), (290, -40)),
        ("llena", 112, 8, 2, (190, -40), (330, 90), (520, 130)),
        ("puntos", 104, 7, 0, (-40, 330), (90, 300), (230, 210), (330, 230)),
        ("seca", 112, 8, 0, (520, 220), (410, 250), (350, 350), (380, 470)),
        ("llena", 116, 9, 3, (-40, 500), (60, 400), (190, 350), (330, 380)),
        ("media", 108, 8, 2, (520, 420), (400, 500), (260, 500), (130, 560)),
        ("puntos", 110, 7, 0, (520, 560), (430, 610), (380, 700), (400, 840)),
        ("llena", 112, 9, 2, (-40, 640), (80, 620), (210, 670), (300, 610)),
        ("media", 104, 8, 0, (-30, 850), (90, 760), (240, 740), (330, 790)),
        ("seca", 78, 8, 1, (300, 830), (330, 690), (300, 590)),
        ("llena", 84, 9, 0, (180, 850), (330, 760), (520, 750)),
        ("blanca", 58, 8, 3, (24, 126), (110, 176), (230, 158), (330, 186)),
        ("blanca", 40, 6, 0, *zigzag(352, 196, 92, 116, 5, 5)),
        ("llena", 34, 5, 0, *zigzag(26, 700, 84, 96, 5, 7)),
        ("blanca", 50, 8, 2, (452, 566), (360, 588), (250, 556)),
        ("llena", 17, 1.2, 0, *corazon(82, 60, 40, -.2)),
        ("blanca", 16, 1.2, 0, *corazon(410, 672, 42, .2)),
        ("blanca", 7, .8, 0, *estrella(404, 62, 42, .15)),
        ("blanca", 13, 3, 0, (150, 770), (200, 742), (240, 776), (290, 748)),
    ]
    alto = [
        ("espray", 150, 2, 0, (40, 60), (240, 90), (450, 50)),
        ("media", 92, 8, 0, (-40, 130), (100, 60), (240, -30)),
        ("llena", 88, 9, 2, (170, -20), (300, 74), (520, 92)),
        ("puntos", 84, 7, 2, (-30, 214), (80, 196), (200, 124), (290, 138)),
        ("seca", 82, 9, 2, (510, 150), (420, 166), (360, 226), (250, 244)),
        ("llena", 80, 10, 4, (24, 272), (120, 226), (230, 214), (330, 172)),
        ("media", 58, 9, 3, (500, 246), (420, 240), (340, 268)),
        ("blanca", 44, 8, 2, (18, 84), (100, 120), (200, 104), (282, 128)),
        ("blanca", 30, 5, 0, *zigzag(388, 122, 66, 78, 5, 4)),
        ("llena", 13, 1.2, 0, *corazon(72, 52, 28, -.2)),
        ("blanca", 13, 1.2, 0, *corazon(96, 226, 29, .2)),
        ("blanca", 6, .8, 0, *estrella(420, 48, 30, .15)),
    ]
    medio = [
        ("espray", 110, 2, 0, (40, 40), (240, 70), (450, 40)),
        ("media", 76, 8, 0, (-40, 96), (90, 46), (210, -30)),
        ("llena", 74, 9, 2, (170, -10), (300, 54), (520, 62)),
        ("puntos", 66, 7, 1, (500, 112), (400, 118), (290, 160)),
        ("llena", 66, 10, 3, (16, 178), (120, 148), (220, 146), (330, 104)),
        ("blanca", 36, 8, 2, (14, 62), (100, 88), (190, 74), (262, 92)),
        ("blanca", 11, 1.2, 0, *corazon(88, 150, 23, -.2)),
        ("blanca", 6, .8, 0, *estrella(424, 40, 25, .15)),
    ]
    bajo = [
        ("media", 54, 8, 0, (-30, 58), (90, 26), (190, -20)),
        ("llena", 56, 9, 1, (150, 0), (290, 38), (510, 36)),
        ("puntos", 44, 7, 0, (490, 78), (380, 76), (270, 98)),
        ("llena", 44, 9, 2, (14, 104), (120, 82), (240, 84), (310, 62)),
        ("blanca", 9, 1.2, 0, *corazon(80, 84, 16, -.2)),
    ]
    D = {"mural": mural(480, 800, 5, entero, 16), "mural_alto": mural(480, 330, 6, alto, 9),
         "mural_medio": mural(480, 226, 7, medio, 6), "mural_bajo": mural(480, 136, 8, bajo, 4)}
    # El pie de la pared, en las pantallas que se quedan cortas.
    D["pie_a"] = mural(480, 150, 21, [
        ("puntos", 54, 8, 0, (-30, 116), (70, 104), (180, 74)),
        ("llena", 54, 10, 0, (520, 92), (400, 116), (270, 112), (150, 134)),
        ("media", 40, 9, 0, (-30, 150), (110, 128), (230, 140)),
        ("llena", 9, 1.2, 0, *corazon(410, 48, 19, .25))], 5, (56, 110))
    D["pie_b"] = mural(480, 150, 34, [
        ("media", 52, 9, 0, (520, 116), (410, 104), (310, 76)),
        ("llena", 54, 10, 0, (-40, 92), (80, 116), (210, 112), (330, 134)),
        ("puntos", 40, 8, 0, (520, 146), (400, 130), (270, 142)),
        ("llena", 4.5, .8, 0, *estrella(66, 42, 24, .15))], 5, (56, 110))
    D["corazon"] = mural(48, 44, 3, [("llena", 7.5, .9, 0, *corazon(24, 21, 16, -.12))])
    return D

def dibujos():
    D = murales()
    o = ["// GENERADO POR herramientas/genmylo.py. Dibujos propios: aquí no hay nada de nadie.", "#include <stdint.h>",
         "typedef struct { int16_t w, h; const uint8_t *bits; } n0_muro_estampa_t;"]
    for n, im in D.items():
        w, h = im.size
        b = bytearray()
        for f in filas_de(im, 127):
            q = bytearray((w + 7) // 8)
            for x, v in enumerate(f):
                if v: q[x // 8] |= 0x80 >> (x % 8)
            b += q
        o += [f"static const uint8_t {n}_bits[] = {{"] + hexa(b) + ["};", f"static const n0_muro_estampa_t E_{n} = {{{w}, {h}, {n}_bits}};"]
    o.append("")
    open(f"{RAIZ}/firmware/nucleo/muro_dibujos.h", "w").write("\n".join(o))
    return D


# --- La letra del panel -------------------------------------------------------------
def contornos(im):
    """El borde de lo pintado, en polígonos: se camina entre los píxeles."""
    w, h = im.size
    p = im.load()
    en = lambda x, y: 0 <= x < w and 0 <= y < h and p[x, y] > 127
    sal = {}
    for y in range(h):
        for x in range(w):
            if not en(x, y): continue
            if not en(x, y - 1): sal.setdefault((x, y), []).append((x + 1, y))
            if not en(x + 1, y): sal.setdefault((x + 1, y), []).append((x + 1, y + 1))
            if not en(x, y + 1): sal.setdefault((x + 1, y + 1), []).append((x, y + 1))
            if not en(x - 1, y): sal.setdefault((x, y + 1), []).append((x, y))
    while sal:
        ini = next(iter(sal)); q, c = ini, []
        while q in sal:
            c.append(q)
            sig = sal[q].pop()
            if not sal[q]: del sal[q]
            q = sig
        yield c

def simple(c, tol):
    """Douglas y Peucker, sin recursión."""
    if len(c) < 8: return c
    c = c + [c[0]]
    guarda, pila = {0, len(c) - 1}, [(0, len(c) // 2), (len(c) // 2, len(c) - 1)]
    guarda.add(len(c) // 2)
    while pila:
        a, b = pila.pop()
        (x0, y0), (x1, y1) = c[a], c[b]
        L, peor, cual = math.hypot(x1 - x0, y1 - y0) or 1, tol, None
        for i in range(a + 1, b):
            e = abs((x1 - x0) * (y0 - c[i][1]) - (x0 - c[i][0]) * (y1 - y0)) / L
            if e > peor: peor, cual = e, i
        if cual is not None: guarda.add(cual); pila += [(a, cual), (cual, b)]
    return [c[i] for i in sorted(guarda)][:-1]

def letra_del_panel():
    k, gl, av, mapa = 4, {}, {}, {}
    e = 7.0 / k  # unidades por punto dibujado: cien de alto son 700
    for cp in SIGNOS:
        n = f"u{cp:04X}"
        im, a = brocha.pintar(chr(cp), k, .8)
        im = im.point(lambda v: 255 if v > 127 else 0)
        pen = TTGlyphPen(None)
        for c in contornos(im):
            c = simple(c, 1.1)
            if len(c) < 3: continue
            area = sum(c[i - 1][0] * c[i][1] - c[i][0] * c[i - 1][1] for i in range(len(c))) / 2
            if abs(area) < 14: continue  # motas
            q = [(round((x - 8 * k) * e), round(((36 + 100) * k - y) * e)) for x, y in c]
            pen.moveTo(q[0])
            for r in q[1:]: pen.lineTo(r)
            pen.closePath()
        gl[n], av[n], mapa[cp] = pen.glyph(), round((a + 4) * 7), n
    gl[".notdef"], av[".notdef"] = TTGlyphPen(None).glyph(), 400
    f = FontBuilder(1000, isTTF=True)
    f.setupGlyphOrder([".notdef"] + list(mapa.values()))
    f.setupCharacterMap(mapa)
    f.setupGlyf(gl)
    f.setupHorizontalMetrics({n: (av[n], gl[n].xMin if gl[n].numberOfContours else 0) for n in av})
    f.setupHorizontalHeader(ascent=930, descent=-170)
    f.setupNameTable({"familyName": "Brocha", "styleName": "Regular", "copyright": "nitr0S, MIT"})
    f.setupOS2(sTypoAscender=930, sTypoDescender=-170, usWinAscent=930, usWinDescent=170, sCapHeight=700, sxHeight=700)
    f.setupPost()
    f.font.flavor = "woff2"
    q = f"{RAIZ}/servidor/internal/consola/letra/Brocha.woff2"
    f.save(q)
    print("Brocha.woff2", os.path.getsize(q))

# --- Lo pintado del panel ------------------------------------------------------------
# Va en temas.css, entre dos marcas. Los brochazos sueltos son máscaras: el color lo pone la
# hoja de estilo.
TINTES = {"rosa": "#d6006d", "naranja": "#ff6b1a", "sol": "#ffd21f", "cielo": "#12b3e6", "violeta": "#6a2bb0", "lima": "#9bd21d"}

def trazo_svg(im, tol, e):
    o = []
    for c in contornos(im):
        c = simple(c, tol)
        if len(c) < 3 or abs(sum(c[i - 1][0] * c[i][1] - c[i][0] * c[i - 1][1] for i in range(len(c)))) < 50: continue
        q = [(round(x * e, 1), round(y * e, 1)) for x, y in c]
        o.append("M" + " ".join(f"{x:g},{y:g}" for x, y in q) + "z")
    return "".join(o)

def pincelada(w, h, sem, seca, k=2, m=0, inclina=0.0):
    """Una pasada horizontal que llena w por h, en grande. `m`, aire alrededor."""
    im = Image.new("L", (int(w * k), int(h * k)), 0)
    pts = brocha.curva([(m, h / 2 + inclina * h), (w * .35, h / 2 - inclina * h * .4), (w * .7, h / 2 + inclina * h * .3), (w - m, h / 2 - inclina * h)], 2)
    brocha.pasada(ImageDraw.Draw(im), pts, h * (1 - 2 * abs(inclina)) - 2, k, random.Random(sem), seca)
    return im.point(lambda v: 255 if v > 127 else 0)

def url(svg): return 'url("data:image/svg+xml,' + svg.replace("#", "%23").replace("<", "%3C").replace(">", "%3E").replace('"', "'") + '")'
def mascara(w, h, d): return url(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" preserveAspectRatio="none"><path d="{d}"/></svg>')

def mancha(W, H, pts, ancho, sem, seca, tol=1.1, corte=60):
    """Una pasada por donde digan los puntos, como un solo contorno."""
    im = Image.new("L", (W + 2 * corte, H + 2 * corte), 0)
    brocha.pasada(ImageDraw.Draw(im), [(x + corte, y + corte) for x, y in brocha.curva(pts, 6)], ancho, 1, random.Random(sem), seca)
    im = im.point(lambda v: 255 if v > 127 else 0)
    return trazo_svg(im, tol, 1), corte

def pintada(W, H, pasadas, sem, gotas, recorte):
    """El muro. Cada pasada: color, ancho de la brocha, lo seca que va y por dónde. Encima, los
    chorretones, las salpicaduras y los corazones."""
    rng, o = random.Random(sem), []
    for i, (color, ancho, seca, chorros, *pts) in enumerate(pasadas):
        d, c = mancha(W, H, pts, ancho, sem * 100 + i, seca)
        tinte = TINTES.get(color, color)
        o.append(f'<path fill="{tinte}" transform="translate(-{c} -{c})" d="{d}"/>')
        q = brocha.curva(pts, 6)
        if ancho > 80:  # las cerdas, que dejan vetas a lo largo
            for _ in range(int(ancho / 11)):
                u, n = rng.uniform(-.44, .44) * ancho, len(q)
                i0 = int(n * rng.uniform(.04, .75)); i1 = min(n - 3, i0 + int(n * rng.uniform(.12, .5)))
                v = []
                for j in list(range(i0, i1, 9)) + [i1]:
                    (x0, y0), (x1, y1) = q[max(j - 1, 0)], q[min(j + 1, n - 1)]
                    h = math.hypot(x1 - x0, y1 - y0) or 1
                    v.append(f"{q[j][0] - (y1 - y0) / h * u:.0f},{q[j][1] + (x1 - x0) / h * u:.0f}")
                claro = rng.random() < .55
                if len(v) > 2: o.append(f'<path d="M{" ".join(v)}" fill="none" stroke="#{"fff" if claro else "000"}" stroke-opacity="{.34 if claro else .17}" stroke-width="{rng.choice((1, 1.5, 2, 3.5, 5)) * (1 if W < 400 else 1.5):g}"/>')
        for _ in range(chorros):  # la pintura que sobra, hacia abajo
            x, y = rng.choice(q[len(q) // 8: -len(q) // 5])
            g, l = rng.choice((3, 4, 5)), rng.uniform(.35, 1.3) * ancho
            y += ancho * .3
            o.append(f'<path fill="{tinte}" d="M{x:.0f} {y:.0f}h{g}v{l:.0f}a{g * .75:.1f} {g * .9:.1f} 0 1 1-{g} 0z"/>')
    colores = [c for c in TINTES.values()] + ["#ffffff"]
    for _ in range(gotas):
        x, y = rng.uniform(0, W), rng.uniform(0, H)
        c = rng.choice(colores)
        for _ in range(rng.randint(2, 7)):
            r = rng.choice((1, 1.4, 1.8, 2.6, 4))
            o.append(f'<circle cx="{x + rng.gauss(0, 16):.0f}" cy="{y + rng.gauss(0, 16):.0f}" r="{r}" fill="{c}"/>')
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" preserveAspectRatio="{recorte}">{"".join(o)}</svg>'

def muro_de_la_columna():
    """La columna de las páginas, de 300 por 900. Encima lleva la lista, así que lo que más se
    ve es lo de arriba, lo de abajo y el canto derecho."""
    return pintada(300, 900, [
        ("violeta", 210, 2.6, 0, (-60, 120), (120, 90), (262, 40)),
        ("rosa", 230, 3.0, 2, (-60, 330), (110, 250), (290, 175)),
        ("cielo", 200, 3.0, 3, (-60, 520), (130, 470), (276, 400)),
        ("naranja", 220, 3.0, 2, (-60, 650), (120, 640), (288, 560)),
        ("sol", 170, 3.2, 3, (-60, 300), (110, 330), (270, 300)),
        ("violeta", 190, 3.0, 2, (-60, 800), (130, 770), (270, 700)),
        ("rosa", 230, 2.8, 0, (-60, 900), (130, 900), (284, 830)),
        ("lima", 90, 3.4, 3, (-40, 610), (90, 560), (190, 520), (280, 470)),
        ("cielo", 70, 3.4, 2, (20, 30), (120, 60), (210, 20), (284, 74)),
        ("sol", 26, 2.2, 0, *zigzag(196, 610, 78, 120, 6)),
        ("#ffffff", 9, 1.4, 0, *zigzag(20, 818, 150, 52, 7, 9)),
        ("naranja", 60, 3.2, 1, (-30, 870), (70, 852), (160, 888), (250, 870)),
        ("#ffffff", 11, 1.2, 0, *corazon(252, 236, 22, .25)),
        ("#0c0b10", 8, 1.2, 0, *corazon(254, 540, 15, -.3)),
    ], 3, 16, "none")

def muro_de_la_entrada():
    """La pared entera, de 1600 por 900, con el yeso a la vista por los bordes."""
    return pintada(1600, 900, [
        ("violeta", 260, 3.4, 0, (-80, 210), (300, 90), (760, 180), (1180, 60), (1500, 130)),
        ("rosa", 300, 3.6, 5, (-80, 560), (260, 470), (620, 330), (980, 420), (1330, 300)),
        ("cielo", 260, 3.6, 5, (1680, 330), (1380, 420), (1060, 560), (760, 520), (420, 660)),
        ("sol", 230, 3.8, 5, (-80, 300), (220, 330), (480, 230), (760, 300), (1010, 210)),
        ("naranja", 250, 3.6, 4, (-80, 800), (240, 740), (560, 790), (900, 690), (1240, 770)),
        ("lima", 170, 3.8, 4, (1680, 620), (1450, 640), (1200, 580), (960, 640)),
        ("rosa", 150, 3.6, 3, (1680, 150), (1440, 210), (1240, 160), (1060, 220)),
        ("violeta", 150, 3.6, 3, (1660, 830), (1400, 800), (1150, 860), (900, 830)),
        ("cielo", 110, 3.6, 3, (-60, 90), (160, 60), (380, 110), (560, 50)),
        ("sol", 44, 2.6, 0, *zigzag(1260, 380, 210, 210, 8, 8)),
        ("naranja", 38, 2.4, 0, *zigzag(80, 130, 190, 150, 7, 10)),
        ("lima", 30, 2.4, 0, *zigzag(190, 560, 150, 110, 6, 12)),
        ("#ffffff", 14, 1.4, 0, *zigzag(1050, 720, 230, 80, 9, 12)),
        ("#ffffff", 17, 1.2, 0, *corazon(262, 412, 46, -.2)),
        ("#0c0b10", 13, 1.2, 0, *corazon(1372, 236, 34, .25)),
        ("#ffffff", 13, 1.2, 0, *corazon(1500, 706, 30, -.3)),
        ("#ffffff", 12, 1.6, 0, (70, 660), (160, 640), (250, 668), (350, 640)),
    ], 5, 44, "xMidYMid slice")

def noche(W, H):
    """El estadio con las pulseras de colores. Lo que no brilla, transparente."""
    rng = random.Random(12)
    colores = ["#ffffff", "#ff4fa3", "#ffd21f", "#38c8ff", "#ff8a3d", "#b58bff", "#b6ea3a"]
    im = Image.new("P", (W, H), 0)
    im.putpalette([0, 0, 0] + [int(c[i:i + 2], 16) for c in colores for i in (1, 3, 5)] + [0] * 720)
    d, cx, esc, pista = ImageDraw.Draw(im), W / 2, H - 22, H * .62
    curva = lambda x, q: ((x - cx) / cx) ** 2 * H * .16 * q
    def luz(x, y, r):
        c = 1 if rng.random() < .16 else rng.randint(2, 7)
        if r < 1: d.point((x, y), c)
        else: d.ellipse((x - r, y - r, x + r, y + r), fill=c)
    y, paso = pista, 5
    while y < esc - 6:
        q, x = (y - pista) / (esc - pista), rng.uniform(0, 14)
        while x < W:
            if rng.random() < .62: luz(x, y + rng.uniform(-3, 3), 1 + q * 2.4)
            x += (9 + q * 22) * rng.uniform(.5, 1.6)
        y += paso + q * 13
    for a, b, dens in ((.03, .42, .36), (.50, .96, .26)):
        n = int(H * .5 * (b - a) / 7)
        for i in range(n):
            q, x = a + (b - a) * i / n, rng.uniform(0, 9)
            while x < W:
                if rng.random() < dens: luz(x, pista - 6 - q * H * .5 - curva(x, .35 + q) + rng.uniform(-2, 2), rng.choice((0, 0, 1)))
                x += rng.uniform(6, 15)
    g = im.load()
    alta = 92
    for yy in range(H):  # el foco
        ancho = 34 + (esc - yy) * .16
        for xx in range(int(cx - 260), int(cx + 260)):
            c = max(0, 1 - abs(xx - cx) / ancho) * min(1, yy / (H * .3)) * (.05 + .42 * (yy / esc) ** 3) if yy < esc else 0
            c = max(c, 1.1 - math.hypot((xx - cx) / 1.25, yy - (esc - alta * .55)) / (alta * .85)) if yy < esc else 0
            if c > 0 and rng.random() < c: g[xx, yy] = 1
    figura(d, cx, esc + 1, alta, 0)
    d.rectangle((0, esc, W, H), fill=0)
    for x in range(W):
        if rng.random() < 1.2 - abs(x - cx) / (W * .45): d.line((x, esc + 4, x, esc + 5), fill=1)
    b = io.BytesIO()
    im.save(b, "PNG", optimize=True, transparency=0, bits=3)
    return b.getvalue()

def tiza(W, sem):
    rng, o, x = random.Random(sem), [], 0
    while x < W:
        n = rng.uniform(5, 38)
        o.append(f"M{x:.0f},{rng.uniform(.2, .9):.1f}h{min(n, W - x):.0f}v{rng.uniform(.9, 1.5):.1f}h-{min(n, W - x):.0f}z")
        x += n + rng.choice((0, 0, 1, 2, 3))
    return url(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} 3"><path d="{"".join(o)}"/></svg>')

def pinturas():
    """Los brochazos pequeños van en la hoja de estilo; los tres cuadros, cada uno en su fichero,
    que así solo los baja quien lleva este tema. En la dirección va su resumen: el navegador los
    guarda para siempre."""
    d = f"{RAIZ}/servidor/internal/consola/estatico"
    V = {
        "brochazo": mascara(600, 70, trazo_svg(pincelada(600, 70, 41, 3.2, 2, 6), 1.2, .5)),
        "toque": mascara(200, 44, trazo_svg(pincelada(200, 44, 8, .75, 3, 3), 1.6, 1 / 3)),
        "raya-ancha": mascara(420, 14, trazo_svg(pincelada(420, 14, 15, 2.4, 3, 4), 1.2, 1 / 3)),
        "tiza": tiza(620, 4),
    }
    for n, f, b in (("muro", "mylo-muro.svg", muro_de_la_columna().encode()), ("mural", "mylo-mural.svg", muro_de_la_entrada().encode()),
                    ("noche", "mylo-noche.png", noche(1800, 640))):
        open(f"{d}/{f}", "wb").write(b)
        V[n] = f"url(/estatico/{f}?v={hashlib.sha256(b).hexdigest()[:8]})"
        print(f, len(b))
    t = open(f"{d}/temas.css").read()
    a, b = "  /* <pintura>: la escribe herramientas/genmylo.py */\n", "  /* </pintura> */"
    i, j = t.index(a) + len(a), t.index(b)
    open(f"{d}/temas.css", "w").write(t[:i] + "".join(f"  --{n}: {v};\n" for n, v in V.items()) + t[j:])

if __name__ == "__main__":
    que = sys.argv[1:] or ["letras", "dibujos", "panel", "pinturas"]
    for n, hace in (("letras", letras), ("dibujos", dibujos), ("panel", letra_del_panel), ("pinturas", pinturas)):
        if n in que: hace()
