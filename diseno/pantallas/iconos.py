"""Iconos del aparato, dibujados sobre una retícula de 64 unidades.

Antes estaban escritos como una matriz de 16 × 16 ampliada ×4. Esa decisión
venía del logo de arranque, que es Geist Pixel y sí es matricial, y arrastraba
al inicio entero a una estética de hace treinta años.

No hace falta. El panel tiene 217 PPI: un trazo de 1 px mide 0,47 mm y una
diagonal se escalona 0,12 mm, que no se ve. Un panel de un bit no obliga a
dibujar en píxeles gordos; solo obliga a que cada punto acabe en negro o en
blanco. Así que los iconos se dibujan con curvas de verdad sobre una retícula
de 64, se componen a ×6 y se reducen antes de umbralizar.

Un solo grosor de trazo para los seis, TRAZO = 4 de 64. Es lo que hace que una
fila de iconos se lea como un juego y no como seis dibujos sueltos.
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))

U = 64        # la retícula en la que se dibuja
S = 6         # se compone a ×6 y se reduce: así las curvas son curvas
TRAZO = 4     # el único grosor de trazo del aparato

_cache = {}


def _e(v):
    """De unidades de retícula a píxeles del lienzo de composición."""
    return v * S


def _caja(x0, y0, x1, y1):
    return [_e(x0), _e(y0), _e(x1), _e(y1)]


def _contorno(mascara, grosor=TRAZO):
    """Convierte una silueta maciza en un contorno de grosor uniforme.

    Erosiona la silueta y le resta el núcleo. Sirve para cualquier forma, y en
    concreto para la nube, que es una unión de círculos y no se puede trazar
    arco a arco sin que se vean las costuras por dentro.
    """
    r = max(1, round(grosor * S / 2))
    return ImageChops.subtract(mascara, mascara.filter(ImageFilter.MinFilter(2 * r + 1)))


# --- Las seis formas ---------------------------------------------------------
#
# Cada función recibe el dibujante del lienzo de composición y pinta con 255.
# Lo que devuelve, si devuelve algo, es una silueta maciza que hay que pasar
# por _contorno; si no devuelve nada, lo que ha pintado ya es el icono.


def _rayos(d, cx, cy, n, r0, r1, grosor):
    for k in range(n):
        a = math.radians(k * 360 / n)
        d.line([_e(cx + r0 * math.cos(a)), _e(cy + r0 * math.sin(a)),
                _e(cx + r1 * math.cos(a)), _e(cy + r1 * math.sin(a))],
               fill=255, width=round(_e(grosor)))


def sol(d):
    """Disco y ocho rayos en cuña.

    Los rayos eran segmentos de grosor constante, y un anillo con ocho palos
    iguales no es un sol: es una rueda de bicicleta. En cuña —anchos donde
    nacen, afilados donde acaban— el icono tiene dirección hacia afuera, que
    es lo que hace que se lea como luz.
    """
    g = round(_e(TRAZO))
    d.ellipse(_caja(19, 19, 45, 45), outline=255, width=g)
    for k in range(8):
        a = math.radians(k * 45)
        ux, uy = math.cos(a), math.sin(a)
        px, py = -uy, ux
        r0, r1, w0, w1 = 17.5, 28.0, 6.0, 2.0
        d.polygon([(_e(32 + r0 * ux + w0 / 2 * px), _e(32 + r0 * uy + w0 / 2 * py)),
                   (_e(32 + r1 * ux + w1 / 2 * px), _e(32 + r1 * uy + w1 / 2 * py)),
                   (_e(32 + r1 * ux - w1 / 2 * px), _e(32 + r1 * uy - w1 / 2 * py)),
                   (_e(32 + r0 * ux - w0 / 2 * px), _e(32 + r0 * uy - w0 / 2 * py))],
                  fill=255)


def _silueta(fn, *a, **k):
    im = Image.new('L', (U * S, U * S), 0)
    fn(ImageDraw.Draw(im), *a, **k)
    return im


def _nube_silueta(d, dy=0, dx=0, e=1.0):
    """La nube maciza: tres lóbulos y una base. Luego se le saca el contorno.

    `e` la escala alrededor de su propio centro, para poder poner una nube
    pequeña detrás de la grande sin repetir los números.
    """
    cx0, cy0 = 35, 41
    for cx, cy, r in ((23, 36, 12), (36, 29, 16), (48, 38, 11)):
        x, y, rr = cx0 + (cx - cx0) * e + dx, cy0 + (cy - cy0) * e + dy, r * e
        d.ellipse(_caja(x - rr, y - rr, x + rr, y + rr), fill=255)
    x0 = cx0 + (11 - cx0) * e + dx
    x1 = cx0 + (59 - cx0) * e + dx
    y0 = cy0 + (34 - cy0) * e + dy
    y1 = cy0 + (49 - cy0) * e + dy
    d.rounded_rectangle(_caja(x0, y0, x1, y1), radius=_e(7 * e), fill=255)


LOBULOS = ((23, 36, 12), (36, 29, 16), (48, 38, 11))
BASE = (11, 34, 59, 49)


def _nube_partes(dy=0):
    """Los lóbulos y la base de la nube, cada pieza por separado."""
    for cx, cy, r in LOBULOS:
        yield ('ovalo', (cx - r, cy - r + dy, cx + r, cy + r + dy))
    x0, y0, x1, y1 = BASE
    yield ('caja', (x0, y0 + dy, x1, y1 + dy))


def _pintar_parte(d, parte):
    tipo, c = parte
    if tipo == 'ovalo':
        d.ellipse(_caja(*c), fill=255)
    else:
        d.rounded_rectangle(_caja(*c), radius=_e(7), fill=255)


def _nube_silueta(d, dy=0):
    """La nube maciza: tres lóbulos y una base. Luego se le saca el contorno."""
    for parte in _nube_partes(dy):
        _pintar_parte(d, parte)


def _nube_dibujada(dy=0):
    """La nube con sus lóbulos marcados por dentro.

    Un contorno pelado es una mancha con borde: dice «nube» y nada más. Lo que
    hace que un icono de nube parezca dibujado y no recortado son las líneas
    de DENTRO, donde un lóbulo monta sobre otro.

    Se sacan sin dibujarlas a mano: se contornea cada lóbulo por separado y se
    deja solo el trozo que cae dentro del interior de la silueta. Lo que queda
    es exactamente el arco por el que ese lóbulo asoma sobre los demás; lo que
    cae en el borde exterior ya lo pinta el contorno de la silueta, y lo que
    cae fuera se tira.
    """
    silueta = Image.new('L', (U * S, U * S), 0)
    ds = ImageDraw.Draw(silueta)
    _nube_silueta(ds, dy)
    r = max(1, round(TRAZO * S / 2))
    interior = silueta.filter(ImageFilter.MinFilter(2 * r + 1))
    dibujo = _contorno(silueta)
    # La base no se contornea por dentro: su línea recta cruzaría la nube de
    # lado a lado y la partiría en dos. Y de cada lóbulo solo vale la parte de
    # ARRIBA: la de abajo cae dentro de la base y dibujaba circunferencias
    # enteras, que convertían la nube en una coliflor.
    techo = Image.new('L', (U * S, U * S), 0)
    ImageDraw.Draw(techo).rectangle(
        [0, 0, U * S, _e(BASE[1] + dy)], fill=255)
    for parte in list(_nube_partes(dy))[:len(LOBULOS)]:
        pieza = Image.new('L', (U * S, U * S), 0)
        _pintar_parte(ImageDraw.Draw(pieza), parte)
        arco = ImageChops.multiply(ImageChops.multiply(_contorno(pieza), interior), techo)
        dibujo = ImageChops.lighter(dibujo, arco)
    return dibujo


def nube(d):
    return _nube_dibujada(), True


def _gota(d, x, y, alto=12):
    """Una gota: punta arriba, panza redonda abajo."""
    r = alto * 0.34
    cy = y + alto - r
    d.ellipse(_caja(x - r, cy - r, x + r, cy + r), fill=255)
    d.polygon([(_e(x), _e(y)), (_e(x + r * 0.95), _e(cy + r * 0.3)),
               (_e(x - r * 0.95), _e(cy + r * 0.3))], fill=255)


def lluvia(d):
    """Nube y tres gotas con forma de gota.

    Antes eran tres rayas inclinadas, que es el símbolo de «viento» tanto como
    el de «lluvia». Con punta y panza no hay duda de qué cae.
    """
    gotas = Image.new('L', (U * S, U * S), 0)
    dg = ImageDraw.Draw(gotas)
    for x, y in ((20, 45), (32, 50), (44, 45)):
        _gota(dg, x, y)
    return ImageChops.lighter(_nube_dibujada(dy=-10), gotas), True


def listas(d):
    """Tres renglones con su viñeta. El glifo de lista de toda la vida."""
    for cy in (18, 32, 46):
        d.rounded_rectangle(_caja(10, cy - 4, 17, cy + 4), radius=_e(1.5), fill=255)
        d.rounded_rectangle(_caja(24, cy - 2, 55, cy + 2), radius=_e(2), fill=255)


def tests(d):
    """Una ficha con su interrogación.

    La interrogación se queda —es la del aparato— pero compuesta en Cantata
    One, la misma tipografía con la que esta pantalla escribe los datos. Un
    icono que usa la letra del aparato pertenece al aparato.
    """
    d.rounded_rectangle(_caja(9, 13, 55, 51), radius=_e(6),
                        outline=255, width=round(_e(TRAZO)))
    f = ImageFont.truetype(os.path.join(AQUI, 'CantataOne.ttf'), round(_e(26)))
    b = f.getbbox('?')
    d.text((_e(32) - (b[0] + b[2]) / 2, _e(32) - (b[1] + b[3]) / 2), '?', font=f, fill=255)


def recordatorios(d):
    """Una campana: cuerpo contorneado, badajo y remache macizos."""
    cuerpo = Image.new('L', (U * S, U * S), 0)
    dc = ImageDraw.Draw(cuerpo)
    puntos = [(_e(32 + 14 * math.cos(math.radians(a))),
               _e(26 + 16 * math.sin(math.radians(a)))) for a in range(180, 361, 6)]
    dc.polygon(puntos + [(_e(46), _e(38)), (_e(52), _e(46)),
                         (_e(12), _e(46)), (_e(18), _e(38))], fill=255)
    d.ellipse(_caja(28.5, 3.5, 35.5, 10.5), fill=255)
    d.pieslice(_caja(27, 41, 37, 51), 0, 180, fill=255)
    return _contorno(cuerpo), True


def estado(d):
    """Un cuadrante con su aguja.

    Antes era una batería, y la batería ya está en la barra de arriba: dos
    dibujos para la misma cosa en la misma pantalla. Un cuadrante dice
    «cómo va el aparato», que es lo que la app enseña, y además habla el
    idioma de panel de instrumentos que ya tiene el marco.
    """
    g = round(_e(TRAZO))
    d.arc(_caja(9, 20, 55, 66), 180, 360, fill=255, width=g)
    ra = math.radians(304)
    d.line([_e(32), _e(43), _e(32 + 20 * math.cos(ra)), _e(43 + 20 * math.sin(ra))],
           fill=255, width=g)
    d.ellipse(_caja(28, 39, 36, 47), fill=255)


# El nombre de cada app y su dibujo. El nombre es el DE LA APP, el mismo que
# usa la consola: el §13 del brief prohíbe llamar a lo mismo de dos maneras
# según la pantalla.
APPS = (
    ('Listas', listas),
    ('Tests', tests),
    ('Recordatorios', recordatorios),
    ('Estado', estado),
)

TIEMPO = {'sol': sol, 'nube': nube, 'lluvia': lluvia}


def mascara(forma, px):
    """La forma reducida a `px` × `px`, como máscara: 255 es tinta."""
    clave = (forma.__name__, px)
    if clave not in _cache:
        lienzo = Image.new('L', (U * S, U * S), 0)
        devuelto = forma(ImageDraw.Draw(lienzo))
        if isinstance(devuelto, tuple):          # ya viene contorneado
            lienzo = ImageChops.lighter(lienzo, devuelto[0])
        elif devuelto is not None:               # es una silueta: contornéala
            lienzo = ImageChops.lighter(lienzo, _contorno(devuelto))
        _cache[clave] = lienzo.resize((px, px), Image.LANCZOS)
    return _cache[clave]


def pintar(im, forma, x, y, px, tinta):
    """Pega la forma en `im` con la esquina en x, y, al tamaño `px`."""
    im.paste(tinta, (round(x), round(y)), mascara(forma, px))


def _bbox_tinta(m):
    """La caja de la TINTA, no la de la retícula.

    Cada forma deja un aire distinto dentro de sus 64 unidades: la nube ocupa
    de la 11 a la 59, el sol de la 6 a la 58, la campana de la 12 a la 52. Si
    se pegan por la esquina de la retícula, sus bordes visibles caen en sitios
    distintos y la columna se descuadra sin que se vea por qué. Alinear por la
    tinta es lo que hace un tipógrafo con los márgenes ópticos, y aquí vale
    igual.
    """
    b = m.getbbox()
    return b if b else (0, 0, m.size[0], m.size[1])


def pintar_izquierda(im, forma, x, cy, px, tinta):
    """Pega la forma con su tinta empezando en `x`, centrada por el ojo en `cy`."""
    m = mascara(forma, px)
    b = _bbox_tinta(m)
    im.paste(tinta, (round(x - b[0]), round(cy - (b[1] + b[3]) / 2)), m)
    return b[2] - b[0]


def pintar_centrado(im, forma, cx, cy, px, tinta):
    """Pega la forma centrada por su tinta en `cx`, `cy`."""
    m = mascara(forma, px)
    b = _bbox_tinta(m)
    im.paste(tinta, (round(cx - (b[0] + b[2]) / 2), round(cy - (b[1] + b[3]) / 2)), m)
