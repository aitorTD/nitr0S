"""alhambra — el pixel art del tema Alhambra.

Dibujo propio, hecho a mano con reglas: nada sale de una foto ni de un juego. Cada punto del
lienzo es un material (yeso, teja, mármol…) y cuánta luz le da; y de ahí salen las dos
versiones, la de color del panel y la de un bit del aparato, que son el mismo patio.
"""
import math, random

(CIELO, YESO, TEJA, MADERA, MARMOL, SOMBRA, AZUL, VERDE, OCRE, NEGRO, BLANCO, HOJA, SUELO, AGUA, METAL, LUZ, SIERRA, NIEVE, PIEDRA, LUNA) = range(20)
# A un bit no hay medias tintas que sujeten una textura: con esto a True, los adornos se dibujan
# a línea y los fondos quedan limpios.
BIT = False
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def azar(*a):
    """Un número entre 0 y 1, siempre el mismo para el mismo sitio."""
    h = 2166136261
    for v in a:
        h = ((h ^ (int(v) & 0xFFFF)) * 16777619) & 0xFFFFFFFF
        h ^= h >> 13
    return (h * 2654435761 & 0xFFFFFFFF) / 2**32


class Lienzo:
    def __init__(s, w, h):
        s.w, s.h = w, h
        s.m = [bytearray(w) for _ in range(h)]
        s.l = [[0.0] * w for _ in range(h)]     # luz
        s.f = [[0.0] * w for _ in range(h)]     # la del farol, aparte
        s.n = [[0.0] * w for _ in range(h)]     # niebla

    def p(s, x, y, m, l):
        if 0 <= x < s.w and 0 <= y < s.h:
            s.m[y][x] = m
            s.l[y][x] = l
            s.f[y][x] = 0.0
            s.n[y][x] = 0.0

    def caja(s, x0, y0, x1, y1, m, l):
        for y in range(y0, y1):
            for x in range(x0, x1): s.p(x, y, m, l(x, y) if callable(l) else l)

    def luz(s, x0, y0, x1, y1, k):
        """Multiplica la luz que ya hay."""
        for y in range(max(0, y0), min(s.h, y1)):
            for x in range(max(0, x0), min(s.w, x1)):
                s.l[y][x] *= k(x, y) if callable(k) else k

    def farol(s, cx, cy, r, fuerza, dentro=None):
        """Luz cálida alrededor de un punto. `dentro` dice a qué puntos llega."""
        for y in range(max(0, cy - r), min(s.h, cy + r + 1)):
            for x in range(max(0, cx - r), min(s.w, cx + r + 1)):
                d = math.hypot(x - cx, (y - cy) * .9) / r
                if d < 1 and (dentro is None or dentro(x, y)):
                    s.f[y][x] = max(s.f[y][x], fuerza * (1 - d) ** 1.35)

    def sprite(s, x0, y0, filas, m, tonos, espejo=False):
        for j, fl in enumerate(filas):
            for i, ch in enumerate(reversed(fl) if espejo else fl):
                if ch in tonos: s.p(x0 + i, y0 + j, m, tonos[ch])


# --- Los adornos ----------------------------------------------------------------------
def sebka(x, y, w=8, h=12):
    """La red de rombos del yeso. Devuelve la luz."""
    v = y % h
    if BIT: return 0 if (abs((x % 8) - 4) + abs((y % 8) - 4)) in (4,) else .3 if (x % 8, y % 8) in ((4, 4),) else 1
    q = abs(v - h / 2) / (h / 2)              # 1 en las puntas, 0 en medio
    o = round((w / 2) * (1 - q))
    u = x % w
    a, b = o % w, (w - o) % w
    if u == a or u == b: return .86
    if u == (a + 1) % w or u == (b + 1) % w: return .34
    if abs(((u + w // 2) % w) - w // 2) < 1 and v in (h // 2 - 0, h // 2 - 1): return .7
    if u == w // 2 and v in (0, 1, h - 1): return .72
    return .46


ATAURIQUE = ["6474665644", "4657446675", "7466564764", "5674475646", "4465766457", "6744654766", "5476476544", "6654467465"]
def ataurique(x, y): return .95 if BIT else .30 + int(ATAURIQUE[y % 8][(x + (y // 8) * 3) % 10]) * .062

CENEFA = ["##############", "#.#...##...#.#", "#..#.#..#.#..#", "#.#...##...#.#", "##############"]
def cenefa(x, y):
    if BIT: return 0 if y % 5 in (0, 4) or (y % 5 == 2 and x % 4 == 0) or (y % 5 in (1, 3) and x % 4 == 2) else 1
    return .8 if CENEFA[y % 5][x % 14] == "#" else .42


def azulejo(x, y, p=8):
    """El alicatado: lazos blancos y rombos de colores."""
    if BIT: return NEGRO, 1 if abs(x % 6 - 3) + abs(y % 6 - 3) in (3,) or (x % 6, y % 6) == (3, 3) else 0
    u, v = (x + y) % p, (x - y) % p
    if u == 0 or v == 0: return BLANCO, .82
    i, j = (x + y) // p, (x - y) // p
    k = [AZUL, VERDE, AZUL, OCRE, NEGRO, AZUL, OCRE, VERDE][int(azar(i % 4, j % 4, 7) * 8)]
    if (u, v) in ((p // 2, p // 2),): return BLANCO, .9
    return k, .72 if u < p // 2 or v < p // 2 else .5


def teja(x, y, ancho=5, alto=6):
    """Teja árabe: un canto redondo que coge la luz y la canal en sombra."""
    c, u = x // ancho, x % ancho
    if BIT: return 0 if u == 4 or (y + (u in (0, 3))) % alto == 0 else 1 if u in (1, 2) else .5
    yy = y + (1 if u in (0, ancho - 1) else 0) + int(azar(c, 5) * 2)
    f, v = yy // alto, yy % alto
    l = (.22, .56, .78, .62, .40)[u * 5 // ancho]
    if v == 0: l *= .45
    elif v == 1: l += .12
    return max(.05, min(1, l + (azar(c, f, 3) - .5) * .26))


# --- Las piezas -------------------------------------------------------------------------
def sol(c, x0, x1, y0, y1, k=1.25):
    """La luz de la tarde, que entra al sesgo por la izquierda."""
    for y in range(y0, y1):
        for x in range(x0, x1):
            if c.m[y][x] in (YESO, MARMOL, TEJA, PIEDRA, HOJA): c.l[y][x] = min(1, c.l[y][x] * k)


def tejado(c, x0, x1, y0, y1, borde=None, k=1.0):
    """Un faldón visto de frente. `borde(y)` da dónde empieza y acaba cada renglón."""
    for y in range(y0, y1):
        a, b = borde(y) if borde else (x0, x1)
        for x in range(a, b): c.p(x, y, TEJA, k * teja(x, y - y1) * (1 if BIT else .78 + .3 * (y - y0) / max(1, y1 - y0)))
        if borde and b - a > 3:
            for q, l in ((a, .82), (a + 1, .5), (b - 1, .42), (b - 2, .66)): c.p(q, y, TEJA, k * (l * (1 if y % 5 else .55) if not BIT else (q == a or q == b - 1)))


def alero(c, x0, x1, y0, y1, k=1.0):
    """El alero de madera: canecillos, y debajo la sombra."""
    for y in range(y0, y1):
        v = y - y0
        for x in range(x0, x1):
            u = (x - x0) % 6
            if v == 0: l = .16
            elif v < 4: l = (.62, .5, .16, .06, .06, .3)[u] * (1 - v * .1)
            elif v == 4: l = .5
            elif v == y1 - y0 - 1: l = .34
            else: l = .26 if (x - x0 + v * 2) % 8 in (0, 1) else .15
            if BIT: l = 1 if v == 4 or (0 < v < 4 and u == 1) else 0
            c.p(x, y, MADERA, l * k)


def columna(c, x, y0, y1, k=1.0, g=4, m=MARMOL):
    """Fuste de mármol, con sus anillos, su basa y su capitel. `y0`, arriba del capitel."""
    L = {3: (.82, .66, .34), 4: (.7, .95, .66, .34), 5: (.6, .95, .85, .6, .3), 6: (.55, .9, 1, .8, .55, .28), 8: (.45, .75, .95, 1, .85, .68, .48, .26)}[g]
    cap = 9 if g < 6 else 14
    for y in range(y0 + cap, y1):
        for i in range(g): c.p(x + i, y, m, L[i] * k)
    for a in (cap + 1, cap + 3, cap + 5):     # anillos
        for i in range(-1, g + 1): c.p(x + i, y0 + a, m, (.5 if i in (-1, g) else L[i] * 1.05) * k)
        for i in range(g): c.p(x + i, y0 + a + 1, m, L[i] * .55 * k)
    for j, (e, l) in enumerate(((0, .7), (1, .95), (1, .4))):  # basa
        for i in range(-e, g + e): c.p(x + i, y1 - 3 + j, m, (l if i < g - 1 else l * .55) * k)
    n = cap                                      # el capitel: cilindro de hojas y cubo
    for j in range(n):
        e = 0 if j > n * .62 else 1 if j > n * .45 else 2
        for i in range(-e, g + e):
            if j == 0: l = .95
            elif j == 1: l = .5
            elif j <= n * .55: l = .84 if (i + j * 2) % 4 in (0, 1) else .4
            else: l = .75 if (i - j) % 3 == 0 else .42
            c.p(x + i, y0 + j, m, l * k * (1 if i < g - 1 else .7))


def arco(tipo, w, h):
    """El hueco: media anchura a cada altura, contada desde la clave. Lista de h números."""
    r, o = w / 2, []
    for j in range(h):
        if tipo == "medio":                      # peraltado, y recogido abajo: casi herradura
            q = r if j >= r else math.sqrt(max(0, r * r - (r - j - .5) ** 2))
            if h - j <= 3: q -= 1.5
        elif tipo == "punta":                   # apuntado, por escalones de mocárabe
            t = min(1, j / (h * .74))
            q = r * (1 - (1 - t) ** 1.75)
            q = r * (math.floor(q / r * 6 + .35) / 6) if t < 1 else r
            q = max(q, 1)
        else:                                      # herradura
            R = r
            q = math.sqrt(max(0, R * R - (R - j - .5) ** 2)) if j < R * 1.45 else R * .86
        o.append(q)
    return o


def pano(c, x0, x1, y0, y1, k, motivo=sebka, marco=True):
    """Un paño de yeso con su marco."""
    for y in range(y0, y1):
        for x in range(x0, x1):
            l = motivo(x - (x0 + x1) // 2, y - y0)
            if marco and (y in (y0, y1 - 1) or x in (x0, x1 - 1)): l = .92 if y == y0 or x == x0 else .3
            c.p(x, y, YESO, l * k)


def vano(c, cx, y0, y1, hueco, dentro, canto=2, k=1.0, mocarabe=False):
    """Abre un arco en lo que haya. `dentro(x, y)` pinta lo de detrás."""
    for j, q in enumerate(hueco):
        y = y0 + j
        a, b = round(cx - q), round(cx + q)
        for x in range(a, b): dentro(x, y)
        s = hueco[j - 1] if j else 0
        for d in range(1, canto + 1):          # el canto del arco, que coge luz por la derecha
            for x, lz in ((a - d, .95 if d == 1 else .6), (b - 1 + d, .72 if d == 1 else .4)):
                c.p(x, y, YESO, lz * k * (1 if (y + d) % 3 or not mocarabe else .55))
        if j == 0:
            for x in range(a - canto, b + canto):
                for d in range(1, canto + 1): c.p(x, y - d, YESO, (.95 if d == 1 else .6) * k)
        elif q > s + .5:
            for x in list(range(a - canto, round(cx - s))) + list(range(round(cx + s), b + canto)):
                for d in range(1, canto + 1): c.p(x, y - d, YESO, (.95 if d == 1 else .55) * k)
        if mocarabe and q - s >= 2:             # el prisma que cuelga del escalón
            for sg in (-1, 1):
                x = round(cx + sg * (q - 1)) - (1 if sg > 0 else 0)
                for d in range(3): c.p(x, y + d, YESO, (.9, .6, .3)[d] * k)
    for y in range(y0 + len(hueco), y1):
        for x in range(round(cx - hueco[-1]), round(cx + hueco[-1])): dentro(x, y)


def lampara(c, cx, y, cadena, grande=False):
    """Un farol que cuelga. `y`, donde cuelga la lámpara."""
    for q in range(cadena): c.p(cx, y - 1 - q, METAL, .5 if q % 2 else .25)
    if grande:
        F = ["....#....", "...###...", "..#####..", ".#######.", "#########", "##o#o#o##", "#ooo#ooo#", "#ooo#ooo#", "#oo*#*oo#", "#oo*#*oo#",
             "#ooo#ooo#", "##o#o#o##", "#########", ".#######.", "..##o##..", "...###...", "....#....", "....#...."]
    else:
        F = [".#.", "###", "#o#", "o*o", "#o#", "###", ".#."]
    w = len(F[0])
    for j, fl in enumerate(F):
        for i, ch in enumerate(fl):
            if ch == "#": c.p(cx - w // 2 + i, y + j, METAL, .75 if i < w // 2 else .45)
            elif ch == "o": c.p(cx - w // 2 + i, y + j, LUZ, .7)
            elif ch == "*": c.p(cx - w // 2 + i, y + j, LUZ, 1)
    return y + len(F) // 2


def galeria(c, x0, x1, suelo, modulo=44, fase=0, k=1.0, faroles=True, cadencia=2, zocalo=True, alto=1.0):
    """La arquería que da la vuelta al patio. `fase`, dónde cae el centro de un arco."""
    H = lambda v: suelo - round(v * alto)
    capitel, clave, techo = H(46), H(72), H(90)
    c.caja(x0, techo, x1, suelo, YESO, lambda x, y: ataurique(x, y) * k)
    prim = (x0 - fase) // modulo - 1
    for i in range(prim, (x1 - fase) // modulo + 2):
        cx = fase + i * modulo + modulo // 2
        w = modulo - 14
        a, b = cx - w // 2 - 3, cx + w // 2 + 3
        recorta = lambda x: x0 <= x < x1
        t = Recorte(c, x0, x1)
        pano(t, a, b, techo + 7, H(54), k)
        luz = faroles and i % cadencia == 0
        fy = clave + 9
        def dentro(x, y, cx=cx, luz=luz):
            if not recorta(x): return
            d = (y - clave) / (suelo - clave)
            l = 0 if BIT else .20 + .10 * d
            m = YESO
            if zocalo and y > suelo - 20 and y < suelo - 3:
                m, q = azulejo(x, y, 6); l = q * (.55 if BIT else .34)
            elif zocalo and y == suelo - 20: l = .42
            elif y > suelo - 20: l = 0 if BIT else .2
            else: l *= .8 + .5 * ataurique(x, y)
            c.p(x, y, m, l * k)
        vano(t, cx, clave, suelo, arco("medio", w, H(46) - clave), dentro, 2, k)
        if luz:
            q = lampara(t, cx, fy, fy - clave)
            t.farol(cx, q, 27, 1.0, lambda x, y, cx=cx: abs(x - cx) < w // 2 + 3)
    for x in range(x0, x1):                          # friso
        for y in range(techo, techo + 6): c.p(x, y, YESO, cenefa(x, y - techo) * k * (.75 if y == techo + 5 else 1))
    for i in range(prim, (x1 - fase) // modulo + 3):  # y las columnas, de dos en dos
        cx = fase + i * modulo
        t = Recorte(c, x0, x1)
        for y in range(capitel, suelo):
            for x in range(max(x0, cx - 7), min(x1, cx + 7)): dentro(x, y, cx)
        t.caja(cx - 7, capitel - 4, cx + 7, capitel, YESO, lambda x, y: (.95 if y == capitel - 4 else .55 if y < capitel - 1 else .3) * k)
        columna(t, cx - 6, capitel, suelo, k, 4)
        columna(t, cx + 2, capitel, suelo, k * .92, 4)
    if not BIT: c.luz(x0, techo, x1, techo + 12, lambda x, y: .42 + .58 * (y - techo) / 12)
    return techo


class Recorte:
    """Un lienzo que no deja pintar fuera de x0..x1."""
    def __init__(s, c, x0, x1): s.c, s.x0, s.x1, s.w, s.h = c, x0, x1, c.w, c.h
    def p(s, x, y, m, l):
        if s.x0 <= x < s.x1: s.c.p(x, y, m, l)
    caja = Lienzo.caja
    sprite = Lienzo.sprite
    def farol(s, cx, cy, r, f, d=None): s.c.farol(cx, cy, r, f, lambda x, y: s.x0 <= x < s.x1 and (d is None or d(x, y)))


def templete(c, cx, suelo, k=1.0, luz=True):
    """El pabellón del Patio de los Leones."""
    W = 56                                        # media anchura
    capitel, techo = suelo - 48, suelo - 116
    x0, x1 = cx - W, cx + W
    c.caja(x0, techo, x1, suelo, YESO, lambda x, y: ataurique(x, y) * k)
    pano(c, x0 + 14, x1 - 14, techo + 8, capitel - 6, k)
    def dentro(x, y):
        d = (y - techo) / (suelo - techo)
        l = 0 if BIT else .16 + .12 * d
        q = abs(x - cx)
        if luz and q < 11 and y > suelo - 62 + q: l = .5   # al fondo, otra puerta encendida
        c.p(x, y, YESO, l * k * (.8 + .5 * ataurique(x, y)))
    for ax, w, h in ((cx - 29, 16, 30), (cx + 29, 16, 30), (cx, 30, 50)):
        vano(c, ax, capitel - h, suelo, arco("punta", w, h), dentro, 3, k, True)
    if luz:
        q = lampara(c, cx, capitel - 24, 18)
        c.farol(cx, q + 8, 46, 1.0, lambda x, y: abs(x - cx) < 40 and y > capitel - 48)
    for x in range(x0, x1):
        for y in range(techo, techo + 7): c.p(x, y, YESO, cenefa(x - cx, y - techo - 1) * k)
        for y in range(capitel - 13, capitel - 8):
            if abs(x - cx) > 42: c.p(x, y, YESO, cenefa(x - cx, y) * k)
    for a, b in ((x0, x0 + 14), (cx - 21, cx - 14), (cx + 14, cx + 21), (x1 - 14, x1)):
        for y in range(capitel, suelo):
            for x in range(a, b): dentro(x, y)
        c.caja(a, capitel - 5, b, capitel, YESO, lambda x, y: (.98 if y == capitel - 5 else .6 if y < capitel - 1 else .28) * k)
    for x in (x0 + 1, x0 + 8, cx - 20, cx + 16, x1 - 12, x1 - 5): columna(c, x, capitel, suelo, k * 1.06, 4)
    if not BIT: c.luz(x0, techo, x1, techo + 16, lambda x, y: .40 + .60 * (y - techo) / 16)
    # El alero, muy volado, y el tejado a cuatro aguas.
    for i in range(12): alero(c, x0 - 3 - i, x1 + 3 + i, techo - i - 1, techo - i, k * (.55 + i * .03)) if i < 5 else None
    alero(c, x0 - 14, x1 + 14, techo - 15, techo - 5, k)
    top = techo - 72
    tejado(c, 0, 0, top, techo - 15, lambda y: (cx - 2 - round((y - top) / (techo - 15 - top) * (W + 15)), cx + 2 + round((y - top) / (techo - 15 - top) * (W + 15))), k)
    for d, (e, l) in enumerate(((0, .9), (1, .7), (1, .5), (0, .8), (2, .7), (2, .45))):
        for x in range(-e, e + 1): c.p(cx + x, top - 6 + d, TEJA, l * (1 if x <= 0 else .7) * k)
    return top


# Los leones se dibujan por su silueta, en unidades de 1/40 de su alto y con el suelo en 0.
# De frente: media anchura a cada altura. De lado, un contorno que mira a la izquierda.
FRENTE = [(40, 1.5), (39.2, 4.2), (38, 5.8), (36, 7.2), (34, 7.7), (31, 7.7), (28.5, 7), (27, 6.4), (25.5, 7.6), (23, 9.2), (19, 9.6), (15, 9.2), (11, 8.4), (3, 8.2), (2, 9.4), (0, 9.4)]
LADO = [(-10, 27.5), (-10.4, 31), (-8, 33), (-5.6, 34.4), (-4.4, 37.6), (-1.5, 39.4), (1.2, 38.8), (2.2, 40), (4, 39.8), (5.2, 37.4), (7.4, 33.4), (9.6, 29.6), (15, 28), (21.5, 28.4),
        (26.4, 25.6), (28.4, 20), (27.6, 12.4), (26.4, 7.4), (27.4, 3), (27.4, 0), (18.4, 0), (18.2, 2), (20.6, 3.4), (20.6, 8), (17.6, 12), (11, 12.4), (8.4, 11), (7.6, 3), (7.6, 0), (-2.4, 0),
        (-2.4, 2), (.2, 3.4), (.4, 11), (-2.6, 15.6), (-4, 21), (-3.6, 25), (-7.4, 25.4)]


def dentro_de(p, x, y):
    o = False
    for i in range(len(p)):
        (x0, y0), (x1, y1) = p[i - 1], p[i]
        if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0: o = not o
    return o


def leon(c, x, suelo, e=1.0, k=1.0, lado=0):
    """Uno de los doce. `lado`: 0 mira hacia aquí; -1, hacia la izquierda; 1, hacia la derecha."""
    def media(h):
        for (h0, w0), (h1, w1) in zip(FRENTE, FRENTE[1:]):
            if h1 <= h <= h0: return w0 + (w1 - w0) * (h0 - h) / (h0 - h1)
        return 0
    def rizo(u, h):                                   # la melena, a mechones
        return (round(u * e) + (2 if round(h * e) // 3 % 2 else 0)) % 4 == 0 and round(h * e) % 3 != 0
    if lado == 0:
        def es(u, h): return abs(u) < media(h) and not (h < 11 and abs(u) < (2.2 if h > 2.5 else 1.1)) or math.hypot(abs(u) - 6.8, h - 36.2) < 2.2
        def luz(u, h):
            l = .80 - .042 * u - .012 * (22 - h)
            a = abs(u)
            if h < 11: l = (.95 if (a - 2) / 6 < .35 and u < 0 or u > 0 and a < 4 else .62) - (.12 if u > 0 else 0)
            elif h < 26: l -= .26 if rizo(u, h) else 0; l -= .2 if h > 24.6 else 0
            else:
                if 33.2 < h < 34.6 and 1.6 < a < 5: l = .12                # los ojos, entornados
                elif 34.6 <= h < 35.6 and 1.2 < a < 6: l = 1
                elif a < 1.5 and 30.4 < h < 32: l = .2                       # la nariz
                elif a < 1.5 and h >= 32: l = 1
                elif a > 3.4 and h < 32.4 and int((h + a * .35) * .62) % 2 == 0: l -= .36   # los surcos de la cara
                elif a < 1.7 and 27.6 < h < 29.6: l = .06                  # y la boca, que es un caño
                elif h < 27.4: l -= .3
            return l
    else:
        def es(u, h): return dentro_de(LADO, u, h)
        def luz(u, h):
            l = .92 - .011 * (u + 10) - .013 * (30 - h)
            if h < 12: l = .95 - .16 * ((u % 20.2) - .5) / 2 if u < 9 else .8 - .15 * (u - 20.6) / 2
            elif h > 26.4 and u < 4:
                if 33 < h < 34.4 and -4.6 < u < -1.6: l = .1
                elif 28 < h < 29 and u < -3.4: l = .14
                elif u < -8.8 and h > 29.6: l = .3
                elif u > -3.4 and h < 32.6 and int((h - u * .3) * .62) % 2 == 0: l -= .34
            elif u < 9.4 - (28 - h) * .12: l -= .28 if rizo(u, h) else 0
            elif abs(math.hypot(u - 22, h - 19) - 7) < .55 and h > 16 and u < 22: l -= .3      # el anca
            return l
    R = round(30 * e)
    if lado:                                            # las patas del otro lado
        for v0, v1 in ((5, 11), (13.6, 18.6)):
            for h in range(0, round(13 * e)):
                for q in range(round(v0 * e), round(v1 * e)): c.p(round(x - lado * q), suelo - 2 - h, MARMOL, .24 * k)
    M = {}
    for yy in range(0, round(42 * e)):
        for xx in range(-R, R + 1):
            u, h = (xx + .5) / e, (yy + .5) / e
            if lado > 0: u = -u
            if es(u, h): M[xx, yy] = (u, h)
    for (xx, yy) in M:                                 # primero, un filo oscuro que lo despega de lo de atrás
        for a, b in ((1, 0), (-1, 0), (0, 1)):
            if (xx + a, yy + b) not in M: c.p(x + xx + a, suelo - 1 - yy - b, MARMOL, .08 * k)
    for (xx, yy), (u, h) in M.items():
        l = luz(u, h)
        der, izq, arr = (xx + 1, yy) not in M, (xx - 1, yy) not in M, (xx, yy + 1) not in M
        if der or (xx + 2, yy) not in M: l -= .34 if der else .18
        if izq: l += .1
        if arr: l += .14
        if yy == 0: l = .3
        if BIT: l = 1 if l > .56 else .5 if l > .4 else 0
        c.p(x + xx, suelo - 1 - yy, MARMOL, max(.05, min(1, l)) * k * (1 if lado <= 0 or BIT else .88))
    if lado == 0:
        for q in range(round(28 * e) - 1): c.p(x, suelo - 1 - q, AGUA, (.95 if q % 3 else .5) * k)
        return
    for q in range(round(29 * e)): c.p(round(x + lado * (10.6 * e + math.sqrt(q) * .9)), suelo - round(28 * e) + q, AGUA, .95 if q % 3 else .6)


def fuente(c, cx, suelo, e=1.0, k=1.0):
    """La taza, y los leones que la sujetan."""
    P = lambda v: round(v * e)
    ty, R, h = suelo - P(58), P(78), P(23)
    c.caja(cx - P(56), ty + h - P(5), cx + P(56), suelo - P(12), MARMOL, lambda x, y: .1 * k)
    for x in (-13, 13): leon(c, cx + P(x), suelo - P(12), e * .86, .36 * k, 0)
    c.caja(cx - P(10), ty + h - 4, cx + P(10), suelo - P(10), MARMOL, lambda x, y: (.3 - .012 * abs(x - cx)) * k)
    labio = max(4, P(6))
    for j in range(h):
        r = R if j < labio else R - round(((j - labio + 1) / (h - labio)) ** 1.9 * R * .36)
        for x in range(cx - r, cx + r):
            u = (x + .5 - cx) / r
            cara = math.floor((u + 1) * 3.5)                    # es de doce lados
            l = (.80, .95, 1, .92, .78, .62, .46)[max(0, min(6, cara))]
            if j == 0: l = 1
            elif j == 1: l *= .72
            elif j == labio - 1: l *= .4
            elif j < labio: l *= .95 if (x - cx + j * 2) % 7 > 1 else .68
            else:
                t = (j - labio) / (h - labio)
                l *= .98 - t * .62
                if j == labio + 1: l *= 1.12
                elif .25 < t < .75 and abs(((x - cx) % P(22)) - P(11)) + abs(t - .5) * 9 < P(4): l *= .7
            c.p(x, ty + j, MARMOL, max(.05, min(1, l)) * k)
    if BIT:
        for y in range(ty, ty + h):
            for x in range(max(0, cx - R), min(c.w, cx + R)):
                if c.m[y][x] == MARMOL and c.l[y][x] > .15:
                    u, j = (x - cx) / R, y - ty
                    c.l[y][x] = 0 if j == labio - 1 else 1 if j < labio and (j != 2 or (x - cx) % 4) else 1 if u < .3 and j < h * .62 else .5 if u < .72 and j < h * .8 else .25
    for x in range(cx - R + 3, cx + R - 3): c.p(x, ty - 1, AGUA, .9 if azar(x // 3, 8) > .4 else .55)
    for j in range(P(11)):                               # el surtidor
        c.p(cx, ty - 2 - j, AGUA, 1 if j % 3 else .7); c.p(cx - 1, ty - 2 - j, AGUA, .75)
    for i in range(P(7)):
        for sg in (-1, 1): c.p(cx + sg * (2 + i), ty - P(11) + round(i * i * .22), AGUA, .9 if i % 2 else .6)
    for x, y, lado, q in ((-52, 5, -1, .94), (52, 5, 1, .95), (-27, 1, 0, .97), (27, 1, 0, .88), (0, -3, 0, 1.06)):
        leon(c, cx + P(x), suelo - P(y), e * 1.12, k * q, lado)


def cielo(c, y1, noche, sem=4, luna=None, nubes=7):
    """El cielo. De noche, estrellas y la luna; siempre, unas nubes largas."""
    rng = random.Random(sem)
    c.caja(0, 0, c.w, y1, CIELO, lambda x, y: 1 - y / y1)
    if noche:
        for _ in range(c.w * y1 // 260):
            x, y = rng.randrange(c.w), int(rng.random() ** 1.5 * y1 * .8)
            c.p(x, y, LUNA, rng.choice((.1, .2, .35, .6, 1)))
        if luna:
            lx, ly, r = luna
            for y in range(ly - r, ly + r + 1):
                for x in range(lx - r, lx + r + 1):
                    if math.hypot(x - lx, y - ly) <= r - .3:
                        m = azar((x - lx) // 4 + 9, (y - ly) // 3 + 9, 7)
                        c.p(x, y, LUNA, 1 if m < .68 else .62)
    for i in range(nubes):
        cx, cy, w, h = rng.uniform(0, c.w), y1 * rng.uniform(.18, .92), rng.uniform(50, 150), rng.uniform(3, 8)
        q = [(rng.uniform(-w, w), rng.uniform(-h * .6, h * .4), rng.uniform(.15, .45) * w, rng.uniform(.4, 1) * h) for _ in range(9)]
        for y in range(int(cy - 2 * h), int(cy + 2 * h)):
            for x in range(int(cx - 1.6 * w), int(cx + 1.6 * w)):
                xx = x % c.w
                if not 0 <= y < y1 or c.m[y][xx] == LUNA and noche and c.l[y][xx] < .95 and False: continue
                d = min(((x - cx - a) / b) ** 2 + ((y - cy - e) / g) ** 2 for a, e, b, g in q)
                if d < 1 and not BIT and y < cy + h * .7: c.n[y][xx] = max(c.n[y][xx], .55 * min(1, (1 - d) * 1.6) * (.55 + .45 * (cy + h - y) / (2 * h)))


def torre(c, x0, x1, y0, y1, k=1.0, almenas=True):
    """Una torre de la muralla: tapia roja, almenas con su caperuza y ventanas pequeñas."""
    w = x1 - x0
    for y in range(y0, y1):
        for x in range(x0, x1):
            u = (x - x0) / w
            l = .74 - .42 * max(0, (u - .72) / .28) + (azar(x // 3, y // 2, 8) - .5) * .16
            if BIT: l = 0 if x in (x0, x1 - 1) or y == y0 else 1 if u < .7 else .5
            elif (y - y0) % 9 == 0: l -= .1
            if y - y0 in (3, 4): l = .9 if y - y0 == 3 else .3
            c.p(x, y, PIEDRA, l * k)
    if almenas:
        n = max(3, w // 9)
        for i in range(n):
            a = x0 + round(i * (w - 5) / (n - 1))
            for j in range(8):
                e = max(0, 3 - j) if j < 3 else 0
                for x in range(a + e, a + 5 - e): c.p(x, y0 - 8 + j, PIEDRA, ((x - a) in (2, 3) and j > 3) if BIT else (.95 if x - a < 2 else .7 if x - a < 4 else .36) * k)
    n = max(1, w // 26)
    for i in range(n):
        cx = x0 + round((i + .5) * w / n)
        for sg in (-3, 2):
            for j in range(8):
                for x in range(3): c.p(cx + sg + x - (1 if sg < 0 else 0), y0 + 12 + j, PIEDRA, .95 if j == 0 and x == 1 and False else .1 if not (j == 0 and x != 1) else .8 * k)


MOCARABE = ["..##..", ".#oo+.", "#oooo+", "#oooo+", "#oooo+", "#+oo++", "##..++", ".#..+."]
MOCARABE_BIT = ["...##...", "..#..#..", ".#....#.", "#......#", "#......#", "#..##..#", "#.#..#.#", "##....##", "#......#"]
def mocarabes(c, x0, x1, curva, filas=6, k=1.0, arriba=None):
    """El arco de mocárabes que cuelga en primer plano. `curva(x)`, por dónde pasa el borde."""
    y_de = lambda x: round(curva(x) / 4) * 4
    for x in range(x0, x1):                         # lo macizo
        for y in range(0, y_de(x) - (0 if BIT else 3)):
            l = 0 if BIT else .10 + .06 * ataurique(x, y) if arriba is None else arriba(x, y)
            c.p(x, y, YESO, l * k)
    if BIT:                                            # menos y mayores, y cada fila entera
        for j in range(filas - 1, -1, -1):
            for i in range(x0 // 8 - 1, x1 // 8 + 2):
                x = i * 8 + (4 if j % 2 else 0)
                y = y_de(x + 4) - 9 - j * 8
                for v, fl in enumerate(MOCARABE_BIT):
                    for u, ch in enumerate(fl): c.p(x + u, y + v, YESO, 0 if ch == "." else (1, 1, .8, .5, .5, .3)[min(5, j)])
        return
    for j in range(filas - 1, -1, -1):
        for i in range(x0 // 6 - 1, x1 // 6 + 2):
            x = i * 6 + (3 if j % 2 else 0)
            y = y_de(x + 3) - 8 - j * 6
            b = k * (1.0 - j * .125) * (.88 + .24 * azar(i, j, 2))
            for v, fl in enumerate(MOCARABE):
                for u, ch in enumerate(fl):
                    if ch != ".": c.p(x + u, y + v, YESO, max(.03, {"#": .92, "+": .58, "o": .13 + .03 * v}[ch] * b))
            c.p(x, y + 8, YESO, .8 * b); c.p(x + 1, y + 8, YESO, .5 * b); c.p(x + 1, y + 9, YESO, .5 * b)


def porton(c, x0, x1, cx, w, techo, suelo, k=1.0, g=8):
    """Las dos columnas gordas y el muro que enmarcan la vista desde la galería."""
    for sg in (-1, 1):
        x = cx + sg * (w // 2) - (g if sg > 0 else 0)
        c.caja(min(x, x + g) - 4, techo, max(x, x + g) + 4, techo + 5, YESO, lambda x, y: (.9 if y == techo else .5 if y < techo + 3 else .2) * k)
        columna(c, x, techo + 5, suelo, k, g)




def colina(c, suelo, k=1.0, cx=None):
    """La Alhambra desde el Albaicín: la muralla, las torres y el bosque, con la sierra detrás."""
    cx = c.w // 2 if cx is None else cx
    B = suelo - 24
    for a, b, y in ((-150, -96, 22), (100, 170, 18), (-40, 20, 12)): torre(c, cx + a, cx + b, B - y, B, k * .72)
    torre(c, cx - 96, cx + 100, B - 9, B + 8, k * .86)
    torre(c, cx - 26, cx + 16, B - 40, B + 8, k)
    torre(c, cx - 74, cx - 54, B - 20, B + 8, k * .92)
    torre(c, cx + 58, cx + 80, B - 24, B + 8, k * .95)
    for a, b, t in ((22, 50, 8), (-52, -30, 6)):
        q = B - 10 - t
        tejado(c, 0, 0, q, B - 10, lambda y, a=a, b=b, q=q, t=t: (cx + a - (y - q) + t // 2, cx + b + (y - q) - t // 2), k)
    rng = random.Random(9)
    for i in range(c.w // 4):
        x = rng.randrange(-4, c.w + 4)
        y = suelo - rng.randint(6, 26) + round(5 * math.sin(x * .03))
        r = rng.randint(4, 8)
        for yy in range(y - r, y + r):
            for xx in range(x - r, x + r + 1):
                d = math.hypot(xx - x, (yy - y) * 1.1) / r
                if d < 1 and yy < suelo and BIT: c.p(xx, yy, HOJA, 1 if (xx - x) + (yy - y) < -r * .2 and azar(xx, yy, 5) < .3 or d > .86 and yy < y else 0)
                elif d < 1 and yy < suelo: c.p(xx, yy, HOJA, max(.04, .62 - .3 * (xx - x) / r - .38 * (yy - y) / r + (azar(xx // 2, yy // 2, 3) - .5) * .4) * k)
    for x, h, w in ((-128, 44, 5), (-112, 36, 4), (-42, 40, 5), (34, 46, 5), (46, 34, 4), (92, 42, 5), (128, 38, 5)): cipres(c, cx + x, suelo - h, suelo - 4, w, k * .9, x)


def cipres(c, cx, y0, y1, w, k=1.0, s=1):
    for y in range(y0, y1):
        t = (y - y0) / (y1 - y0)
        q = w * min(1, t * 2.4) ** .7 * (1 - .25 * max(0, t - .7) / .3)
        for x in range(round(cx - q), round(cx + q) + 1):
            r = azar(x // 2 + s, (y + x) // 3, 9)
            if abs(x - cx) > q - 1.5 and r < .45: continue
            l = .5 - .34 * (x - cx) / max(1, q) + (r - .5) * .5
            if BIT: l = 1 if r > .72 and x < cx + 1 else 0
            c.p(x, y, HOJA, max(.05, min(1, l)) * k)


def sierra(c, y0, base, alto, sem=1, k=1.0):
    """Sierra Nevada: cuerdas que bajan, y la nieve en la cara que mira al sol."""
    rng = random.Random(sem)
    def cresta(paso, amp, w):                          # una línea rota, cada vez más fina
        p = [rng.uniform(-1, 1) for _ in range(w // paso + 3)]
        return lambda x: amp * (p[x // paso] + (p[x // paso + 1] - p[x // paso]) * (x % paso) / paso)
    F = [cresta(p, a, c.w) for p, a in ((64, .5), (27, .3), (11, .15), (5, .06))]
    H = [sum(f(x) for f in F) for x in range(c.w)]
    for x in range(c.w):
        top = round(base - alto * (.62 + .38 * H[x]))
        for y in range(max(0, top), y0):
            d = y - top
            q = min(c.w - 1, max(0, x + round(d * .55 * (1 if azar(x // 19, 3) > .5 else -1))))
            cara = H[min(c.w - 1, q + 3)] - H[max(0, q - 3)]
            n = d < alto * (.30 + .22 * azar((x + d // 2) // 5, 8)) 
            l = .92 if cara > .02 else .55 if cara > -.05 else .2
            if BIT: n, l = True, 0 if d < 1 else 1 if l > .9 else .6 if l > .5 else .3
            c.p(x, y, NIEVE if n else SIERRA, l * k)


def losas(c, y0, y1, k=1.0, fuga=None, brillo=.42):
    """El suelo de mármol, en perspectiva y recién regado: en él se ve lo de arriba."""
    cx = fuga if fuga is not None else c.w // 2
    H = y1 - y0
    for y in range(y0, y1):
        t = (y - y0 + .5) / H
        z = 1 / (t * .9 + .1)
        fila, antes = int(z * 2.2), int(1 / (max(0, (y - 1 - y0 + .5) / H) * .9 + .1) * 2.2)
        d = y - y0
        o = round(math.sin(d * .8 + math.sin(d * .21) * 2) * d / 40)
        s = y0 - 1 - round(d * 1.02)
        for x in range(c.w):
            u = (x - cx) * z / 46 + (fila % 2) * .5
            l = .44 + .16 * t + (azar(math.floor(u), fila, 5) - .5) * .13
            f = 0
            if s >= 0:
                xs = min(c.w - 1, max(0, x + o))
                q = c.l[s][xs]
                if c.m[s][xs] in (YESO, TEJA, MADERA, HOJA): q *= .62
                elif c.m[s][xs] in (AZUL, VERDE, OCRE, NEGRO): q *= .3
                elif c.m[s][xs] == CIELO: q = .8
                w = brillo * (1 - t * .45)
                l = l * (1 - w) + q * w
                f = c.f[s][xs] * .8 * (1 - t * .5)
            if y > y0 and antes != fila: l *= .62
            elif abs(u - round(u)) < z * .0125: l *= .74
            if BIT:
                l = .9 * q * (1 - t) ** 1.5 if s >= 0 and d % 3 and c.m[s][xs] == MARMOL else 0
                if antes != fila and y > y0: l = .3 * (1 - t)
                f *= (1 - t)
            c.p(x, y, SUELO, max(0, min(1, l)) * k)
            c.f[y][x] = f


# --- A color ------------------------------------------------------------------------------
def hexa(h): return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5))
def rampa(s): return [hexa(v) for v in s.split()]


def a_color(c, pal, farol, niebla, candela=1.0):
    """Una imagen RGB. Cada material tiene su escala de color, y entre dos escalones se trama."""
    from PIL import Image
    R = {k: rampa(v) for k, v in pal.items()}
    im = Image.new("RGB", (c.w, c.h))
    px = im.load()
    fr, nb = hexa(farol), hexa(niebla)
    for y in range(c.h):
        for x in range(c.w):
            r = R[c.m[y][x]]
            u = (BAYER[y % 4][x % 4] + .5) / 16 - .5
            q = c.l[y][x] * (len(r) - 1) + u * .62
            p = r[max(0, min(len(r) - 1, round(q)))]
            f = max(0, min(1, round(c.f[y][x] * candela * 6 + u * .8) / 6))
            if f > 0:
                b = .25 + c.l[y][x]
                p = tuple(min(255, int(p[i] * (1 - f * .35) + fr[i] * f * (.30 + .75 * b))) for i in range(3))
            n = max(0, min(1, round(c.n[y][x] * 8 + u * .9) / 8))
            if n > 0: p = tuple(int(p[i] * (1 - n) + nb[i] * n) for i in range(3))
            px[x, y] = p
    return im


# --- A un bit -------------------------------------------------------------------------------
TRAMA = [0, 1 / 8, 1 / 4, 1 / 2, 3 / 4, 1]  # las que se ven regulares
def a_un_bit(c, tono, contraste=1.0):
    """`tono[m]` = (de, a): lo claro que sale ese material sin luz y con toda. 1 es blanco."""
    from PIL import Image
    im = Image.new("L", (c.w, c.h), 0)
    px = im.load()
    for y in range(c.h):
        for x in range(c.w):
            a, b = tono[c.m[y][x]]
            v = a + (b - a) * c.l[y][x] + c.f[y][x] * .75
            v = max(0, min(1, (v - .5) * contraste + .5)) * (1 - c.n[y][x]) + c.n[y][x]
            v = min(TRAMA, key=lambda t: abs(t - v))
            px[x, y] = 255 if v * 16 > BAYER[y % 4][x % 4] + .01 else 0
    return im
