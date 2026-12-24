"""menhir — el pixel art del tema Menhir.

Un prado de noche, un corro de piedras hincadas y la luna que sale entre ellas. Los grabados son
cazoletas y anillos con su canalillo, como los de los petroglifos de verdad. Todo es dibujo
propio, hecho con reglas: no sale de ninguna foto ni de ningún juego. El lienzo es el de
alhambra.py: cada punto es un material y la luz que le da.
"""
import math
from alhambra import Lienzo, azar

CIELO, MONTE, PRADO, ROCA, SURCO, TALLO, LUNA, GENTE, VACIO, MUSGO = range(10)


def ruido(x, s):
    """Una línea que sube y baja suave, entre -1 y 1."""
    i = math.floor(x)
    t = x - i
    t = t * t * (3 - 2 * t)
    return (azar(i + 500, s) * (1 - t) + azar(i + 501, s) * t) * 2 - 1


def mancha(x, y, s):
    """Lo mismo, en dos direcciones."""
    j = math.floor(y)
    t = y - j
    t = t * t * (3 - 2 * t)
    return ruido(x, s + 131 * j) * (1 - t) + ruido(x, s + 131 * (j + 1)) * t


MARES = ((-.42, -.38, .3), (-.12, -.5, .2), (-.52, .02, .22), (.3, -.18, .2), (.5, .12, .16), (-.2, .42, .13), (.12, .62, .1))
def cielo(c, y1, luna, sem=3, cuantas=.004, halo=2.6, bruma=.3):
    """`luna` = (x, y, r). El cielo se aclara alrededor de ella y hacia el horizonte."""
    lx, ly, r = luna
    for y in range(y1):
        for x in range(c.w):
            d = math.hypot(x - lx, y - ly)
            if d <= r + .3:
                # Los mares: unas pocas manchas de borde roto.
                u, v = (x - lx) / r, (y - ly) / r
                m = max(q - math.hypot(u - a, (v - b) * 1.15) for a, b, q in MARES) + .13 * mancha(u * 4 + 20, v * 4 + 20, sem)
                c.p(x, y, LUNA, .5 if m > .06 else .74 if m > -.03 else 1)
                continue
            l = max(0, 1 - (d - r) / (r * halo)) ** 2 * .62 + max(0, y / y1 - .45) * bruma
            c.p(x, y, CIELO, l)
            if azar(x, y, sem) < cuantas * (1 - y / y1 * .6) and d > r * 1.9:
                c.p(x, y, LUNA, 1)
                if azar(x, y, 9) < .12:
                    for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)): c.p(x + a, y + b, CIELO, .55)


def monte(c, y0, alto, sem, k=1.0, m=MONTE, luz=.7, paso=46, fin=None):
    """Una loma. Devuelve la altura del borde en cada columna."""
    borde = []
    for x in range(c.w):
        y = y0 - alto * (.5 + .5 * ruido(x / paso, sem)) - 1.6 * ruido(x / 7, sem + 1)
        borde.append(round(y))
        for j in range(round(y), fin or c.h):
            t = (j - y) / 26
            c.p(x, j, m, max(0, luz * (1 - t) + .14 * ruido((x + j * 2) / 9, sem + j // 5)) * k)
    return borde


def silueta(w, h, sem, ladeo=0.0):
    """Por cada renglón de una piedra hincada, dónde empieza y dónde acaba."""
    f = []
    pico = .3 + .4 * azar(sem, 1)  # a qué lado tiene la punta
    for j in range(h):
        t = j / h
        q = min(1, (j + 1.5) / (w * .5))             # la cabeza
        a = -w / 2 * (.7 + .3 * t ** .8)
        b = w / 2 * (.7 + .3 * t ** .7)
        cima = (pico - .5) * w
        a = cima + (a - cima) * q ** .5
        b = cima + (b - cima) * q ** .62
        o = ladeo * (1 - t) * h
        f.append((round(a + o + ruido(j / 7, sem) * w * .05 + ruido(j / 2.5, sem + 3) * .6),
                  round(b + o + ruido(j / 8, sem + 7) * w * .06 + ruido(j / 2.5, sem + 5) * .6)))
    return f


def piedra(c, cx, base, w, h, sem, ladeo=0.0, k=1.0, lado=-1, musgo=True, lasca=95):
    """Una piedra hincada, con la luz entrándole por `lado`. Devuelve qué puntos son suyos."""
    f, y0, suyos = silueta(w, h, sem, ladeo), base - h, set()
    n = max(4, int(w * h / lasca))
    # La piedra está hecha de lascas: cada punto es de la que tiene más cerca.
    L = [(f[int(azar(sem, i, 1) * h)], int(azar(sem, i, 1) * h), azar(sem, i, 2), azar(sem, i, 3)) for i in range(n)]
    L = [(a + (b - a) * u, j, v) for (a, b), j, u, v in L]
    grande = lasca > 200
    for j, (a, b) in enumerate(f):
        if b - a < w * (.3 if grande else .16) and j < h / 4: continue  # la punta no acaba en un hilo
        for x in range(a, b + 1):
            d = sorted((math.hypot((x - p) * 1.25, (j - q) * .7), v, p) for p, q, v in L)[:2]
            t = (x - a) / max(1, b - a)
            t = t if lado < 0 else 1 - t            # 0 donde da la luz
            l = .86 - t * .72 + (d[0][1] - .5) * .34
            if d[1][0] - d[0][0] < .85: l *= .5     # la junta entre dos lascas
            if t < (2.6 if grande else 1.6) / max(2, b - a) or (j < 3 and t < .6): l = 1.0
            if j > h - 6: l *= .55 + .08 * (h - j)
            m = ROCA
            if musgo and azar(sem, x // 3, j // 2) < .5 * (j / h) ** 3 and t > .2: m, l = MUSGO, l * .9
            c.p(cx + x, y0 + j, m, max(0, min(1, l)) * k)
            suyos.add((cx + x, y0 + j))
    return suyos


def grabado(c, dentro, cx, cy, r, sem=0, k=1.0, cola=0, luz=0):
    """Una cazoleta con sus anillos y el canalillo que los corta y sale hacia abajo."""
    g = math.pi / 2 + (azar(sem, 4) - .5) * .9
    ux, uy = math.cos(g), math.sin(g)
    n = []
    for y in range(-r - 1, r + 2):
        for x in range(-r - 1, r + 2):
            d = math.hypot(x, y) + ruido(math.atan2(y, x) * 2 + 9, sem) * .35
            canal = x * ux + y * uy > 0 and abs(x * uy - y * ux) < 2.1
            if d <= 1.6 or (d > 3 and d <= r + .4 and (r - d) % 3.6 < 1.15 and not canal): n.append((cx + x, cy + y))
    x, y = cx + ux * 2, cy + uy * 2
    for i in range(int(r * 1.25 + cola)):
        n.append((round(x), round(y)))
        x += ux * .55 + ruido(i / 7, sem + 20) * .55
        y += .95
    for p in n:
        if p in dentro: c.p(*p, SURCO, k)
    if luz: c.farol(cx, cy, int(r * 1.9), luz, lambda a, b: (a, b) in dentro)
    return n


def hierba(c, borde, alto, sem, k=1.0, cada=1, m=TALLO, viento=1.0, x0=0, x1=None, onda=0.0):
    """Tallos que nacen en `borde(x)` y que el viento tumba hacia la derecha, por oleadas."""
    for x in range(x0, x1 or c.w, cada):
        if azar(x, sem, 1) < .22: continue
        ola = .5 + .5 * math.sin(x / 17 + sem + onda) * math.cos(x / 41 - onda)
        h = max(2, alto * (.35 + .65 * azar(x, sem, 2) ** 1.6) * (.75 + .4 * ola))
        y = borde(x) + int(azar(x, sem, 3) * 3)
        brillo = .55 + .55 * azar(x, sem, 4)
        for j in range(2 * int(h)):                     # a medio paso, que el tallo no se quede a puntos
            t = j / 2 / h
            xx = int(x + viento * (t ** 1.9) * h * (.35 + .55 * ola))
            c.p(xx % c.w if x1 is None else xx, int(y - j / 2 * (1 - .22 * t * viento)), m, min(1, (.15 + .85 * t) * brillo) * k)


def persona(c, x, y, l=0.0):
    """Alguien de pie, muy pequeño: con esto se ve lo grande que es lo demás."""
    for j, fl in enumerate((".##.", ".##.", "####", "####", "####", ".##.", ".##.", ".##.")):
        for i, q in enumerate(fl):
            if q == "#": c.p(x + i - 2, y - 8 + j, GENTE, l)


CORRO = ((-74, 26, 60, 11), (-46, 16, 46, 12), (-24, 12, 37, 13), (26, 12, 38, 14), (50, 17, 47, 15), (80, 27, 63, 16))
def corro(c, cx, y, e=1.0, k=1.0, luz=0, cola=3):
    """Las seis piedras, abiertas en el centro."""
    for i, (dx, w, h, s) in enumerate(CORRO):
        w, h = round(w * e), round(h * e)
        b = y + round(abs(dx) * .1 * e)
        d = piedra(c, cx + round(dx * e), b, w, h, s, .05 * (1 if dx < 0 else -1), k * (.8 if abs(dx) < 40 else 1), 1 if dx < 0 else -1)
        if w >= 9: grabado(c, d, cx + round(dx * e) + (0 if dx < 0 else 0), b - round(h * .6), max(3, round(w * .3)), s, 1, cola * e, luz)


def lasca(x, y, sem, tam):
    """De qué lasca es un punto, en una pared entera: (su tono, a cuánto está de la junta)."""
    i, j, d = math.floor(x / tam), math.floor(y / (tam * 1.7)), []
    for b in (j - 1, j, j + 1):
        for a in (i - 1, i, i + 1):
            p, q = (a + azar(a + 90, b, sem)) * tam, (b + azar(a + 90, b, sem + 1)) * tam * 1.7
            d.append((math.hypot((x - p) * 1.25, (y - q) * .7), azar(a + 90, b, sem + 2)))
    d.sort()
    return d[0][1], d[1][0] - d[0][0]
