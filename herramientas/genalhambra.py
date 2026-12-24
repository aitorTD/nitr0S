#!/usr/bin/env python3
"""Lo que lleva dibujado el tema Alhambra, en el aparato y en el panel.

    genalhambra.py [dibujos] [pinturas] [letras] [panel]

dibujos   firmware/nucleo/patio_dibujos.h, las estampas de un bit
pinturas  los cuadros del panel, en color, y lo pequeño que va en temas.css
letras    firmware/nucleo/fuente_alhambra.c
panel     servidor/internal/consola/letra/Calamo.woff2

Las piezas del patio están en alhambra.py. Aquí se juntan. Necesita Pillow, y para las letras,
fonttools.
"""
import hashlib, io, math, os, random, sys
from PIL import Image
import alhambra
from alhambra import *

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# --- Las escenas -----------------------------------------------------------------------
def leones(W, H, suelo, noche, sem=4, luna=(178, 52, 13), e=1.25, pie=88, atras=True):
    """El patio de los Leones, de frente."""
    c = Lienzo(W, H)
    cx = W // 2
    t = suelo - 62
    cielo(c, t, noche, sem, luna and (cx + luna[0], luna[1], luna[2]))
    sierra(c, t - 10, t - 24, 80, 3)
    if atras: torre(c, cx - 190, cx - 104, suelo - 144, t - 10, .85)
    for x, y, w in ((-308, 204, 11), (-276, 178, 8), (-218, 170, 8), (177, 196, 11), (212, 174, 8), (308, 200, 12), (-420, 190, 10), (-460, 168, 8), (404, 176, 8), (452, 206, 12)):
        cipres(c, cx + x, suelo - y, t - 10, w, .8, x)
    tt = galeria(c, 0, W, suelo, 44, cx % 44)
    alero(c, 0, W, tt - 11, tt)
    tejado(c, 0, W, tt - 34, tt - 11)
    templete(c, cx, suelo)
    losas(c, suelo, H)
    if pie: fuente(c, cx, suelo + pie, e)
    return c

def desde_la_galeria(W=240, H=400):
    """Lo mismo, de noche y desde dentro, con el arco de mocárabes delante."""
    suelo, cx = 254, W // 2
    c = leones(W, H, suelo, True, 6, (66, 104, 11), 1.1, 78, False)
    mocarabes(c, 0, W, lambda x: 28 + 84 * (abs(x - cx) / 120) ** 1.6, 5)
    porton(c, 0, W, cx, W - 4, 112, H, 1, 8)
    c.farol(cx, lampara(c, cx, 34, 8, True), 36, 1.0)
    return c

def la_fuente(W=170, H=80):
    c = Lienzo(W, H)
    c.caja(0, 0, W, H, CIELO, 1)
    fuente(c, W // 2, H - 4, 1.0)
    borde = [(x, y) for y in range(1, H - 1) for x in range(1, W - 1) if c.m[y][x] == MARMOL and CIELO in (c.m[y - 1][x], c.m[y][x - 1], c.m[y][x + 1])]
    for x, y in borde: c.l[y][x] = 0
    return c

# --- El aparato --------------------------------------------------------------------------
# Lo claro que sale cada material a un bit, sin luz y con toda. De noche el cielo es negro.
NOCHE = {CIELO: (0, 0), YESO: (0, 1), TEJA: (-.1, .8), MADERA: (0, .6), MARMOL: (0, 1.2), NEGRO: (0, 1), AZUL: (0, 1), VERDE: (0, 1), OCRE: (0, 1), BLANCO: (0, 1),
         HOJA: (0, .9), SUELO: (0, 1), AGUA: (0, 1.2), METAL: (0, .8), LUZ: (1, 1), SIERRA: (0, .4), NIEVE: (0, .85), PIEDRA: (0, .55), LUNA: (.4, 1), SOMBRA: (0, 0)}
DIA = dict(NOCHE)
DIA.update({CIELO: (1, 1), NIEVE: (0, 1), PIEDRA: (0, 1), TEJA: (0, .6), HOJA: (0, 1), AGUA: (.7, -.2)})

# Un farol de latón calado, para colgar en lo blanco o en lo negro.
FAROL = [".......#.......", "......#.#......", ".......#.......", "......###......", ".....#####.....", "....#######....", "...#########...", "..###########..",
         ".#.#.#.#.#.#.#.", "###############", "#.....#.#.....#", "#..#..#.#..#..#", "#.###.#.#.###.#", "###.###.###.###", "#.###.#.#.###.#", "#..#..#.#..#..#",
         "#.....#.#.....#", "###############", ".#.#.#.#.#.#.#.", "..###########..", "...##.#.#.##...", "....##.#.##....", ".....#####.....", "......###......",
         ".......#.......", "......###......", ".......#......."]

def dibujos():
    alhambra.BIT = True
    D = {"noche": (a_un_bit(desde_la_galeria(), NOCHE), 255),
         "fuente": (a_un_bit(la_fuente(), DIA), 0)}
    f = Image.new("L", (15, 27), 255)
    for y, fl in enumerate(FAROL):
        for x, ch in enumerate(fl):
            if ch == "#": f.putpixel((x, y), 0)
    D["farol"] = (f, 0)
    alhambra.BIT = False
    o = ["// GENERADO POR herramientas/genalhambra.py. Dibujos propios: aquí no hay nada de nadie.", "#include <stdint.h>",
         "// Cada punto de estos son dos por dos en la pantalla.",
         "typedef struct { int16_t w, h; const uint8_t *bits; } n0_patio_estampa_t;"]
    for n, (im, tinta) in D.items():
        w, h = im.size
        d, b = im.tobytes(), bytearray()
        for y in range(h):
            q = bytearray((w + 7) // 8)
            for x in range(w):
                if d[y * w + x] == tinta: q[x // 8] |= 0x80 >> (x % 8)
            b += q
        o += [f"static const uint8_t {n}_bits[] = {{"] + ["    " + "".join(f"0x{v:02X}," for v in b[i:i + 24]) for i in range(0, len(b), 24)]
        o += ["};", f"static const n0_patio_estampa_t E_{n} = {{{w}, {h}, {n}_bits}};"]
    open(f"{RAIZ}/firmware/nucleo/patio_dibujos.h", "w").write("\n".join(o) + "\n")
    return D

# --- La letra ----------------------------------------------------------------------------
def letras():
    import calamo, letras as g
    o = ["// GENERADO POR herramientas/genalhambra.py. No editar a mano.", "//", "// Dibujo propio: calamo.py.", "", '#include "fuente.h"', ""]
    for n, cuales, alto, pluma, umbral, sep in (("titulo", g.SIGNOS, 27, 17, 112, 5), ("reloj", g.CIFRAS, 65, 18.5, 128, 4), ("contador", g.MINUTOS, 112, 18, 128, 4)):
        bits, gl = bytearray(), []
        for cp in cuales:
            k, e = 8, alto / 100
            im, av = calamo.pintar(chr(cp), k, pluma)
            im = im.resize((max(1, round(im.width * e / k)), round(im.height * e / k)), Image.BOX)
            filas, ox, oy = g.recortar(g.filas_de(im, umbral), -round(8 * e), -round(36 * e) - alto)
            w, h = (len(filas[0]) if filas else 0), len(filas)
            gl.append((cp, w, h, ox, oy, round((av + sep) * e), len(bits)))
            for fl in filas:
                q = bytearray((w + 7) // 8)
                for x, v in enumerate(fl):
                    if v: q[x // 8] |= 0x80 >> (x % 8)
                bits += q
        assert len(bits) < 65536 and all(max(w, h, a, abs(x), abs(y)) < 128 for _, w, h, x, y, a, _ in gl), n
        asc = max(-q[4] for q in gl if chr(q[0]) in "ÁÉÑÜAbdl0")
        desc = max(q[4] + q[2] for q in gl if chr(q[0]) in "gjpqyQ0")
        c = f"n0_fuente_alhambra_{n}"
        o += [f"static const uint8_t {c}_bits[] = {{"] + g.hexa(bits) + ["};", f"static const n0_glifo_t {c}_glifos[] = {{"]
        o += [f"    {{0x{q:04X}, {w}, {h}, {x}, {y}, {a}, {off}}}," for q, w, h, x, y, a, off in gl]
        o += ["};", f'const n0_fuente_t {c} = {{"alhambra_{n}", {asc + desc + 1}, {asc}, {len(gl)}, {c}_glifos, {c}_bits}};', ""]
        print(c, "alto", asc + desc + 1, "ascenso", asc, "bytes", len(bits))
    open(f"{RAIZ}/firmware/nucleo/fuente_alhambra.c", "w").write("\n".join(o))

# --- El panel ------------------------------------------------------------------------------
# Las mismas piezas, en color: de día con el sol de Granada, y de noche a la luz de los faroles.
SOL = {CIELO: "#e9d9bd #dfe0d2 #b9d3d6 #8fbccb", YESO: "#3a2a2b #694c3f #9a7556 #c79f72 #e5c796 #f6e6c0", TEJA: "#3b2320 #6a3a2b #9a5a3c #c18257 #dca97b",
       MADERA: "#1d1315 #3a2420 #5d3b2c #86583d", MARMOL: "#4a4548 #827b78 #b5aca1 #ddd5c6 #fbf6e9", AZUL: "#12203f #1e3f78 #2f66ad", VERDE: "#12322a #1f5a45 #3d8a62",
       OCRE: "#5a3a17 #a56b20 #dfa03a", NEGRO: "#15131a #2a2630 #3d3844", BLANCO: "#7d766e #c9c1b2 #f7f1e2", HOJA: "#14221d #24402d #3d6239 #67854a #a0ac62",
       SUELO: "#8f8478 #c2b6a4 #e6dcca #fbf5e8", AGUA: "#3d6d78 #7fb0b4 #d8eeea", METAL: "#241a16 #5a4024 #a87a34", LUZ: "#f2a93b #ffd978 #fff6cf",
       SIERRA: "#8ea2ad #a7b8bd #c3ccc7", NIEVE: "#c3d0d6 #e6ebe8 #fffdf6", PIEDRA: "#6e4433 #a96f4b #dca877", SOMBRA: "#000000 #000000", LUNA: "#ffffff #ffffff"}
FAROLES = {CIELO: "#2a3350 #1c2442 #121833 #0b1026", YESO: "#0d0b18 #1b1828 #2f2a3d #4a4353 #6d6270 #938693", TEJA: "#0c0a16 #1a1626 #2c2536 #453a48 #64545c",
           MADERA: "#05050b #0d0b14 #1a151f #2b2229", MARMOL: "#141726 #2c3248 #505a74 #828da6 #c3cbd9", AZUL: "#070a1a #101a3c #1c3268", VERDE: "#07100f #0f2522 #1c4038",
           OCRE: "#140e10 #35261c #65491f", NEGRO: "#030308 #08080f #101019", BLANCO: "#1c1f31 #454b61 #8890a5", HOJA: "#05080f #0a121a #131f26 #203037 #33474a",
           SUELO: "#0b0d1a #1a1f33 #313a54 #56627e #8d9ab3", AGUA: "#16233c #4a6788 #b4d3e4", METAL: "#0a0608 #3a2412 #8a5a22", LUZ: "#f09a32 #ffcf6b #fff3c4",
           SIERRA: "#0f1429 #18203b #243052", NIEVE: "#2b3757 #475779 #7788a8", PIEDRA: "#120f1c #2a2233 #473747", SOMBRA: "#000000 #000000", LUNA: "#ffffff #ffffff"}
ANCHO = 132  # el de la columna de las páginas, a dos puntos de pantalla cada uno

def en_color(c, noche, candela=1.0):
    return a_color(c, FAROLES, "#ff9d3a", "#4a567e", candela) if noche else a_color(c, SOL, "#ffb84d", "#f4ead6", .4 * candela)

def png(im, hay=None):
    """Con paleta. Si hay `hay(x, y)`, lo demás queda transparente."""
    w, h = im.size
    if len(im.getcolors(1 << 20)) > 255: im = im.quantize(255, dither=Image.Dither.NONE).convert("RGB")
    px, pal, o = im.load(), {}, Image.new("P", (w, h), 0)
    q = o.load()
    for y in range(h):
        for x in range(w):
            if hay is None or hay(x, y): q[x, y] = pal.setdefault(px[x, y], len(pal) + 1)
    o.putpalette([0, 0, 0] + [v for p in pal for v in p])
    b = io.BytesIO()
    o.save(b, "PNG", optimize=True, **({} if hay is None else {"transparency": 0}))
    return b.getvalue()

def pared(noche):
    """El muro de la columna: arriba, una ventana con arco para el logotipo; luego yeso liso, que
    ahí van las páginas; y a la derecha una columna de mármol a toda altura."""
    W, H = ANCHO, 1100
    c = Lienzo(W, H)
    liso = .3 if noche else .97
    c.caja(0, 0, W, H, YESO, liso)
    c.caja(0, 0, W, 2, YESO, .1)
    pano(c, 0, W, 2, 72, .85 if noche else 1)
    cx, n = (W - 14) // 2, 50
    # Un arco rebajado, de lóbulos.
    r = 53
    hueco = []
    for j in range(n):
        t = min(1, j / 24)
        q = r * math.sqrt(1 - (1 - t) ** 2.2)
        hueco.append(max(5, min(r, round((q + 2.4 * abs(math.sin(t * math.pi * 4))) / 2) * 2)))
    estrellas = {(int(azar(i, 1) * W), 16 + int(azar(i, 2) * 40)) for i in range(26)}
    def dentro(x, y):
        c.p(x, y, CIELO, 1 if noche else .0)
        if noche: c.l[y][x] = 1 - max(0, (y - 40) / 40)
        else: c.p(x, y, AZUL, .5 - .5 * (y < 26) * (26 - y) / 26)
        if noche and (x, y) in estrellas: c.p(x, y, LUNA, 1)
    vano(c, cx, 15, 15 + n, hueco, dentro, 2, 1.0, True)
    for y in range(15 + n, 72):                     # el alféizar
        for x in range(cx - 58, cx + 58): c.p(x, y, YESO, (.95 if y == 15 + n else .55 if y < 70 else .3))
    for y in range(72, 77):
        for x in range(W): c.p(x, y, YESO, cenefa(x, y - 72) * (.8 if noche else 1))
    for x in range(W): c.p(x, 77, YESO, .12 if noche else .5)
    for x in range(W - 14, W - 11):                 # la sombra de la columna en la pared
        c.luz(x, 0, x + 1, H, .8 if not noche else .7)
    c.caja(W - 2, 0, W, H, SOMBRA, 0)                # de la columna para allá, la calle
    columna(c, W - 10, 2, H, .8 if noche else 1, 8)
    c.caja(W - 12, 0, W, 2, MARMOL, .9 if not noche else .5)
    return c

def lazo(x, y, p=18):
    """El alicatado: estrellas de ocho con su cinta blanca, y cruces entre medias."""
    i, j = x // p, y // p
    dx, dy = x % p - p // 2, y % p - p // 2
    a, b = max(abs(dx), abs(dy)), abs(dx) + abs(dy)
    d = min(a / 5, b / 7)                             # el cuadrado y el rombo, uno sobre otro
    if a <= 1: return BLANCO, .9
    if d <= .82: return ((AZUL, .95), (VERDE, .8), (OCRE, .85), (AZUL, .6))[(i + 2 * j) % 4]
    if d <= 1.02: return BLANCO, .9
    u, v = min(abs(dx), p // 2 - abs(dx)), min(abs(dy), p // 2 - abs(dy))
    if abs(abs(dx) - abs(dy)) < 1 and b > 12: return BLANCO, .75
    return (NEGRO, .5) if abs(dx) > abs(dy) else (VERDE, .45) if (i + j) % 2 else (AZUL, .35)

def zocalo(noche):
    """El alicatado de abajo, con su remate de almenas."""
    W, H = ANCHO, 66
    c = Lienzo(W, H)
    k = 1
    alm = 9
    for y in range(H):
        for x in range(W):
            u = abs(x % 12 - 6)
            if y < alm:
                if u <= y // 3 * 2 + 1: c.p(x, y, BLANCO if u > y // 3 * 2 or y % 3 == 0 and u > y // 3 * 2 - 2 else AZUL if (x // 12) % 2 else VERDE, .8)
                continue
            if y in (alm, H - 6): c.p(x, y, BLANCO, .9)
            elif y in (alm + 1, H - 5): c.p(x, y, NEGRO, .3)
            elif y > H - 5: c.p(x, y, MARMOL, (.9, .7, .6, .35)[min(3, y - H + 4)])
            else: c.p(x, y, *lazo(x + 4, y - alm - 2))
    vacio = [[y < alm and abs(x % 12 - 6) > y // 3 * 2 + 1 for x in range(W)] for y in range(H)]
    g = 8
    x0 = W - 10
    for y in range(H):
        for x in range(W - 2, W): vacio[y][x] = True
    L = (.45, .75, .95, 1, .85, .68, .48, .26)
    for y in range(H - 5):                             # sigue la columna, y su basa
        for i in range(-3, g + 3):
            e = 0 if y < H - 14 else 2 if y in (H - 14, H - 13) else 0 if y < H - 10 else 2 + (y >= H - 7)
            if -e <= i < g + e:
                l = L[max(0, min(7, i))] * (1 if y not in (H - 12, H - 8) else .6)
                c.p(x0 + i, y, MARMOL, l * (.8 if noche else 1))
                if 0 <= x0 + i < W: vacio[y][x0 + i] = False
    return c, vacio

def lejos(noche):
    """La Alhambra desde el Albaicín, sin cielo: el cielo es la página."""
    W, H = 640, 104
    c = Lienzo(W, H)
    c.caja(0, 0, W, H, SOMBRA, 0)
    sierra(c, H - 8, H - 46, 52, 5, .9)
    for y in range(H - 52, H - 8):                      # la bruma del valle, a los pies de la sierra
        for x in range(W):
            if c.m[y][x] != SOMBRA: c.n[y][x] = max(0, (y - H + 52) / 60) * (.6 if noche else 1)
    for x in range(W):                                  # el monte
        for y in range(H - 13 + round(3 * math.sin(x * .017) + 2 * math.sin(x * .05)), H): c.p(x, y, HOJA, .3 - (y - H + 16) * .012)
    colina(c, H, 1, 430)
    if noche:                                              # y las ventanas encendidas
        for x, y in ((-2, -50), (-2, -49), (4, -50), (4, -49), (-66, -34), (68, -36), (68, -35), (74, -36), (-120, -30), (-136, -30), (128, -29), (146, -29)):
            c.p(430 + x, H + y, LUZ, .6); c.farol(430 + x, H + y, 9, .8, lambda a, b: c.m[b][a] not in (SOMBRA, NIEVE, SIERRA))
    return c

def chorros(c, noche, x0, y0, x1, y1, n=4):
    """El agua de la fuente en `n` pasos, uno al lado de otro y sin nada más."""
    w, h = x1 - x0, y1 - y0
    o, hay = Image.new("RGB", (w * n, h)), set()
    antes = [f[:] for f in c.l]
    for k in range(n):
        for y in range(y0, y1):
            for x in range(x0, x1):
                if c.m[y][x] == AGUA:
                    c.l[y][x] = max(0, min(1, (1, .75, .3, .6)[(y - k) % 4] * .7 + antes[y][x] * .3))
                    hay.add((x - x0 + w * k, y - y0))
        o.paste(en_color(c, noche).crop((x0, y0, x1, y1)), (w * k, 0))
    c.l = antes
    return png(o, lambda x, y: (x, y) in hay)

def de(noche):
    """Los cuadros de una hora del día."""
    n, o = "noche" if noche else "dia", {}
    c = pared(noche)
    o[f"pared-{n}"] = png(en_color(c, noche), lambda x, y: c.m[y][x] != SOMBRA)
    z, vacio = zocalo(noche)
    o[f"zocalo-{n}"] = png(en_color(z, noche), lambda x, y: not vacio[y][x])
    c = lejos(noche)
    o[f"lejos-{n}"] = png(en_color(c, noche), lambda x, y: c.m[y][x] != SOMBRA)
    W, H, suelo = 1040, 375, 262
    c, cx = leones(W, H, suelo, noche), W // 2
    if noche:                                           # la luz de los faroles que va y viene, aparte
        alta, baja = en_color(c, True), en_color(c, True, .72)
        a, b = alta.load(), baja.load()
        o["patio-noche"], o["candiles"] = png(baja), png(alta, lambda x, y: a[x, y] != b[x, y])
    else:
        sol(c, 0, W, 0, suelo, 1.08)
        for y in range(suelo, H):                       # al sol, el mármol deslumbra y no hay faroles
            for x in range(W):
                c.f[y][x] = 0
                if c.m[y][x] == SUELO: c.l[y][x] = min(1, c.l[y][x] * .85 + .3)
        o["patio-dia"] = png(en_color(c, False))
    o[f"agua-{n}"] = chorros(c, noche, cx - 100, 262, cx + 100, 362)
    return o

def pinturas():
    """Cada cuadro en su fichero, que así solo los baja quien lleva este tema. En la dirección va
    su resumen: el navegador los guarda para siempre."""
    from multiprocessing import Pool
    d, V = f"{RAIZ}/servidor/internal/consola/estatico", {}
    with Pool(2) as p: juntos = p.map(de, (False, True))
    for n, b in [q for o in juntos for q in o.items()]:
        open(f"{d}/alhambra-{n}.png", "wb").write(b)
        V[n] = f"url(/estatico/alhambra-{n}.png?v={hashlib.sha256(b).hexdigest()[:8]})"
        print(f"alhambra-{n}.png", len(b))
    t = open(f"{d}/temas.css").read()
    a, b = "  /* <patio>: lo escribe herramientas/genalhambra.py */\n", "  /* </patio> */"
    i, j = t.index(a) + len(a), t.index(b)
    open(f"{d}/temas.css", "w").write(t[:i] + "".join(f"  --{n}: {v};\n" for n, v in V.items()) + t[j:])

def letra_del_panel():
    import calamo, letras as g
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    k, gl, av, mapa = 6, {}, {}, {}
    e = 7.0 / k  # unidades por punto dibujado: cien de alto son 700
    for cp in g.SIGNOS:
        n = f"u{cp:04X}"
        im, a = calamo.pintar(chr(cp), k)
        im = im.point(lambda v: 255 if v > 127 else 0)
        pen = TTGlyphPen(None)
        for c in g.contornos(im):
            c = g.simple(c, 1.0)
            if len(c) < 3: continue
            area = sum(c[i - 1][0] * c[i][1] - c[i][0] * c[i - 1][1] for i in range(len(c))) / 2
            if abs(area) < 20: continue
            q = [(round((x - 8 * k) * e), round(((36 + 100) * k - y) * e)) for x, y in c]
            pen.moveTo(q[0])
            for r in q[1:]: pen.lineTo(r)
            pen.closePath()
        gl[n], av[n], mapa[cp] = pen.glyph(), round((a + 5) * 7), n
    gl[".notdef"], av[".notdef"] = TTGlyphPen(None).glyph(), 400
    f = FontBuilder(1000, isTTF=True)
    f.setupGlyphOrder([".notdef"] + list(mapa.values()))
    f.setupCharacterMap(mapa)
    f.setupGlyf(gl)
    f.setupHorizontalMetrics({n: (av[n], gl[n].xMin if gl[n].numberOfContours else 0) for n in av})
    f.setupHorizontalHeader(ascent=930, descent=-230)
    f.setupNameTable({"familyName": "Calamo", "styleName": "Regular", "copyright": "nitr0S, MIT"})
    f.setupOS2(sTypoAscender=930, sTypoDescender=-230, usWinAscent=930, usWinDescent=230, sCapHeight=700, sxHeight=480)
    f.setupPost()
    f.font.flavor = "woff2"
    q = f"{RAIZ}/servidor/internal/consola/letra/Calamo.woff2"
    f.save(q)
    print("Calamo.woff2", os.path.getsize(q))

if __name__ == "__main__":
    que = sys.argv[1:] or ["dibujos", "letras", "panel", "pinturas"]
    for n, hace in (("dibujos", dibujos), ("letras", letras), ("panel", letra_del_panel), ("pinturas", pinturas)):
        if n in que: hace()
