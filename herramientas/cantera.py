"""cantera — la letra del tema Menhir, tallada en piedra.

Sale de Space Grotesk (OFL 1.1), la misma que ya sirve el panel. Aquí se le quitan las curvas: un
cincel no hace redondos, hace facetas. Lo recto se queda recto y lo redondo pasa a unos pocos
cortes. La licencia de lo que sale es también la OFL.
"""
import math, os
from PIL import Image, ImageDraw
from fontTools.pens.basePen import BasePen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORTE = 17  # lo que se aparta un corte de la curva que quita, en milésimas de letra


class _Trazos(BasePen):
    """Los contornos, en polígonos con muchos puntos."""
    def __init__(s, g):
        super().__init__(g)
        s.todo = []
    def _moveTo(s, p): s.todo.append([p])
    def _lineTo(s, p): s.todo[-1].append(p)
    def _curveToOne(s, a, b, c):
        o = s.todo[-1][-1]
        for k in range(1, 13):
            t = k / 12
            s.todo[-1].append(tuple((1 - t) ** 3 * o[i] + 3 * (1 - t) ** 2 * t * a[i] + 3 * (1 - t) * t * t * b[i] + t ** 3 * c[i] for i in (0, 1)))
    def _closePath(s): pass


def _facetas(c, tol):
    """Douglas y Peucker desde las esquinas de los extremos, que así el corte cae igual en todas."""
    c = [p for i, p in enumerate(c) if math.dist(p, c[i - 1]) > .5]
    if len(c) < 4: return c
    fijos = sorted({min(range(len(c)), key=lambda i: (f(c[i]), i)) for f in (
        lambda p: p[0], lambda p: -p[0], lambda p: p[1], lambda p: -p[1])})
    guarda = set(fijos)
    pila = [(a, b if b > a else b + len(c)) for a, b in zip(fijos, fijos[1:] + fijos[:1])]
    while pila:
        a, b = pila.pop()
        (x0, y0), (x1, y1) = c[a % len(c)], c[b % len(c)]
        L, peor, cual = math.hypot(x1 - x0, y1 - y0), tol, None
        for i in range(a + 1, b):
            x, y = c[i % len(c)]
            e = abs((x1 - x0) * (y0 - y) - (x0 - x) * (y1 - y0)) / L if L > 1 else math.hypot(x - x0, y - y0)
            if e > peor: peor, cual = e, i
        if cual is not None:
            guarda.add(cual % len(c))
            pila += [(a, cual), (cual, b)]
    return [c[i] for i in sorted(guarda)]


class Letra:
    def __init__(s, peso):
        f = instantiateVariableFont(TTFont(f"{RAIZ}/servidor/internal/consola/letra/SpaceGrotesk.woff2"), {"wght": peso})
        s.f, s.g, s.m = f, f.getGlyphSet(), f.getBestCmap()

    def cortes(s, ch):
        """(contornos, avance) en milésimas, con la y hacia arriba."""
        n = s.m[ord(ch)]
        p = _Trazos(s.g)
        s.g[n].draw(p)
        return [q for q in (_facetas(c, CORTE) for c in p.todo) if len(q) > 2], s.g[n].width

    def pintar(s, ch, e):
        """A `e` puntos por milésima. 60 de aire a la izquierda y la línea base a 1100."""
        cs, a = s.cortes(ch)
        im = Image.new("1", (int((a + 160) * e), int(1500 * e)), 0)
        # Lo de fuera va en un sentido y los huecos en el otro. Primero se junta y luego se vacía.
        giro = lambda c: sum(c[i - 1][0] * c[i][1] - c[i][0] * c[i - 1][1] for i in range(len(c)))
        for c in sorted(cs, key=lambda c: giro(c) > 0):
            ImageDraw.Draw(im).polygon([((x + 60) * e, (1100 - y) * e) for x, y in c], fill=int(giro(c) < 0))
        return im.convert("L"), a
