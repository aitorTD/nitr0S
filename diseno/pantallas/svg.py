"""Los mismos iconos, en SVG, para el renderizador del móvil.

El aparato pinta los iconos como manchas de un bit: `iconos.py` compone la
forma a ×6 y la umbraliza, porque el e-ink no sabe hacer otra cosa. El móvil
no tiene esa limitación, y el README del firmware es explícito: copiar en un
móvil las limitaciones de un panel de un bit no da fidelidad, da una
aplicación peor.

Así que de los iconos se comparte LA GEOMETRÍA, no los píxeles. Los números de
este fichero son los mismos de `iconos.py` —la misma retícula de 64, el mismo
grosor de trazo— y lo que cambia es cómo se expresan: aquí son trazos de SVG
de verdad, con sus uniones y sus remates redondos, que en una pantalla de 3x
se ven mejor que cualquier umbralizado.

La nube no se puede escribir a mano: su contorno es la unión de tres lóbulos y
una base, y los arcos de dentro son los trozos de cada lóbulo que asoman sobre
los demás. Eso se calcula aquí, con la misma geometría que usa el aparato, y
sale un `path` exacto.
"""
import math

from iconos import BASE, LOBULOS, TRAZO

PASO = 0.25          # grados de muestreo al recorrer una circunferencia
EPS = 0.05


def _partes(dy=0):
    partes = [('circulo', cx, cy + dy, r) for cx, cy, r in LOBULOS]
    x0, y0, x1, y1 = BASE
    partes.append(('caja', x0, y0 + dy, x1, y1 + dy, 7))
    return partes


def _dentro(p, parte):
    x, y = p
    if parte[0] == 'circulo':
        _, cx, cy, r = parte
        return math.hypot(x - cx, y - cy) < r - EPS
    _, x0, y0, x1, y1, rad = parte
    if not (x0 - EPS < x < x1 + EPS and y0 - EPS < y < y1 + EPS):
        return False
    # Caja de esquinas redondeadas: fuera solo si cae en el cuadrante de una
    # esquina y más lejos del centro de esa esquina que el radio.
    qx = min(max(x, x0 + rad), x1 - rad)
    qy = min(max(y, y0 + rad), y1 - rad)
    return math.hypot(x - qx, y - qy) < rad - EPS


def _tramos(marcas):
    """Agrupa una vuelta de muestras booleanas en tramos [desde, hasta) de True.

    La vuelta es circular, así que un tramo que cruza el 0 se cose con el
    último.
    """
    n = len(marcas)
    bordes = [k for k in range(n) if marcas[k] and not marcas[k - 1]]
    if not bordes:
        return [(0, n)] if marcas[0] else []
    tramos = []
    for ini in bordes:
        fin = ini
        while marcas[fin % n]:
            fin += 1
        tramos.append((ini, fin))
    return tramos


def _arco(cx, cy, r, a0, a1):
    """Un arco de circunferencia como subtrazado de SVG.

    SVG mide igual que PIL —y que esta retícula—: la y crece hacia abajo, así
    que un ángulo que crece va en el sentido de las agujas del reloj y el
    `sweep-flag` es 1.
    """
    p0 = (cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0)))
    p1 = (cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1)))
    grande = 1 if (a1 - a0) % 360 > 180 else 0
    return (f'M{p0[0]:.2f} {p0[1]:.2f}'
            f'A{r:.2f} {r:.2f} 0 {grande} 1 {p1[0]:.2f} {p1[1]:.2f}')


def _recta(p0, p1):
    return f'M{p0[0]:.2f} {p0[1]:.2f}L{p1[0]:.2f} {p1[1]:.2f}'


def _contorno_circulo(parte, otras, fuera=True):
    """Los tramos de una circunferencia que NO caen dentro de ninguna otra
    parte —el contorno de la unión— o los que sí —los arcos de dentro—."""
    _, cx, cy, r = parte
    n = int(360 / PASO)
    marcas = []
    for k in range(n):
        a = math.radians(k * PASO)
        p = (cx + r * math.cos(a), cy + r * math.sin(a))
        oculto = any(_dentro(p, o) for o in otras)
        marcas.append(not oculto if fuera else oculto)
    return [_arco(cx, cy, r, i * PASO, f * PASO) for i, f in _tramos(marcas)]


def _contorno_caja(parte, otras):
    """Los tramos del borde de la base que no caen dentro de ningún lóbulo."""
    _, x0, y0, x1, y1, rad = parte
    lados = [((x0 + rad, y0), (x1 - rad, y0)), ((x1, y0 + rad), (x1, y1 - rad)),
             ((x1 - rad, y1), (x0 + rad, y1)), ((x0, y1 - rad), (x0, y0 + rad))]
    esquinas = [(x1 - rad, y0 + rad, 270), (x1 - rad, y1 - rad, 0),
                (x0 + rad, y1 - rad, 90), (x0 + rad, y0 + rad, 180)]
    trozos = []
    for (a, b) in lados:
        n = max(2, int(math.dist(a, b) * 4))
        marcas = []
        for k in range(n):
            t = k / (n - 1)
            p = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
            marcas.append(not any(_dentro(p, o) for o in otras))
        for i, f in _tramos(marcas):
            if f - i < 2:
                continue
            t0, t1 = i / (n - 1), min(f - 1, n - 1) / (n - 1)
            trozos.append(_recta((a[0] + (b[0] - a[0]) * t0, a[1] + (b[1] - a[1]) * t0),
                                 (a[0] + (b[0] - a[0]) * t1, a[1] + (b[1] - a[1]) * t1)))
    for (cx, cy, a0) in esquinas:
        n = int(90 / PASO)
        marcas = []
        for k in range(n):
            a = math.radians(a0 + k * PASO)
            p = (cx + rad * math.cos(a), cy + rad * math.sin(a))
            marcas.append(not any(_dentro(p, o) for o in otras))
        for i, f in _tramos(marcas):
            if f - i < 2:
                continue
            trozos.append(_arco(cx, cy, rad, a0 + i * PASO, a0 + (f - 1) * PASO))
    return trozos


def nube(dy=0):
    """El contorno de la nube más los arcos con los que se marcan sus lóbulos.

    Mismo criterio que en el aparato: de cada lóbulo se marca por dentro solo
    el trozo que queda tapado por otra parte Y por encima de la base. La línea
    recta de la base no se marca nunca: cruzaría la nube de lado a lado.
    """
    partes = _partes(dy)
    techo = BASE[1] + dy
    trozos = []
    for k, parte in enumerate(partes):
        otras = [o for j, o in enumerate(partes) if j != k]
        if parte[0] == 'circulo':
            trozos += _contorno_circulo(parte, otras)
        else:
            trozos += _contorno_caja(parte, otras)
    for k, parte in enumerate(partes[:len(LOBULOS)]):
        _, cx, cy, r = parte
        otras = [o for j, o in enumerate(partes) if j != k]
        n = int(360 / PASO)
        marcas = []
        for i in range(n):
            a = math.radians(i * PASO)
            p = (cx + r * math.cos(a), cy + r * math.sin(a))
            marcas.append(any(_dentro(p, o) for o in otras) and p[1] < techo)
        for i, f in _tramos(marcas):
            if f - i < 4:
                continue
            trozos.append(_arco(cx, cy, r, i * PASO, (f - 1) * PASO))
    return ''.join(trozos)


def gota(x, y, alto=12):
    """Una gota: punta arriba, panza redonda abajo. Maciza, como en el aparato."""
    r = alto * 0.34
    cy = y + alto - r
    return (f'M{x:.2f} {y:.2f}'
            f'C{x + r:.2f} {y + alto * 0.45:.2f} {x + r:.2f} {cy:.2f} {x + r:.2f} {cy:.2f}'
            f'A{r:.2f} {r:.2f} 0 1 1 {x - r:.2f} {cy:.2f}'
            f'C{x - r:.2f} {cy:.2f} {x - r:.2f} {y + alto * 0.45:.2f} {x:.2f} {y:.2f}Z')


def rayos_sol():
    """Los ocho rayos en cuña, como polígonos."""
    out = []
    for k in range(8):
        a = math.radians(k * 45)
        ux, uy = math.cos(a), math.sin(a)
        px, py = -uy, ux
        r0, r1, w0, w1 = 17.5, 28.0, 6.0, 2.0
        pts = [(32 + r0 * ux + w0 / 2 * px, 32 + r0 * uy + w0 / 2 * py),
               (32 + r1 * ux + w1 / 2 * px, 32 + r1 * uy + w1 / 2 * py),
               (32 + r1 * ux - w1 / 2 * px, 32 + r1 * uy - w1 / 2 * py),
               (32 + r0 * ux - w0 / 2 * px, 32 + r0 * uy - w0 / 2 * py)]
        out.append('M' + 'L'.join(f'{x:.2f} {y:.2f}' for x, y in pts) + 'Z')
    return ''.join(out)


def campana():
    """La campana: cúpula, faldón y base, en un solo trazado cerrado."""
    pts = [(32 + 14 * math.cos(math.radians(a)), 26 + 16 * math.sin(math.radians(a)))
           for a in range(180, 361, 6)]
    pts += [(46, 38), (52, 46), (12, 46), (18, 38)]
    return 'M' + 'L'.join(f'{x:.2f} {y:.2f}' for x, y in pts) + 'Z'


def cuadrante():
    """El arco del cuadrante y su aguja."""
    arco = _arco(32, 43, 23, 180, 360)
    a = math.radians(304)
    aguja = _recta((32, 43), (32 + 20 * math.cos(a), 43 + 20 * math.sin(a)))
    return arco, aguja


ICONOS = {}


def construir():
    """Los siete iconos, cada uno como la lista de elementos SVG que lo forman.

    Lo que en el aparato es una mancha maciza aquí es `fill`; lo que es un
    contorno es `stroke`, con el mismo grosor de la retícula.
    """
    t = TRAZO
    ICONOS['listas'] = ''.join(
        f'<rect x="10" y="{cy - 4}" width="7" height="8" rx="1.5" fill="currentColor"/>'
        f'<rect x="24" y="{cy - 2}" width="31" height="4" rx="2" fill="currentColor"/>'
        for cy in (18, 32, 46))
    ICONOS['tests'] = (
        f'<rect x="9" y="13" width="46" height="38" rx="6" fill="none" '
        f'stroke="currentColor" stroke-width="{t}"/>'
        f'<text x="32" y="32" text-anchor="middle" dominant-baseline="central" '
        f'font-family="Georgia, \'Times New Roman\', serif" font-size="26" '
        f'fill="currentColor">?</text>')
    ICONOS['recordatorios'] = (
        f'<path d="{campana()}" fill="none" stroke="currentColor" stroke-width="{t}" '
        f'stroke-linejoin="round"/>'
        f'<circle cx="32" cy="7" r="3.5" fill="currentColor"/>'
        f'<path d="M27 46A5 5 0 0 0 37 46Z" fill="currentColor"/>')
    arco, aguja = cuadrante()
    ICONOS['estado'] = (
        f'<path d="{arco}" fill="none" stroke="currentColor" stroke-width="{t}" '
        f'stroke-linecap="round"/>'
        f'<path d="{aguja}" fill="none" stroke="currentColor" stroke-width="{t}" '
        f'stroke-linecap="round"/>'
        f'<circle cx="32" cy="43" r="4" fill="currentColor"/>')
    ICONOS['sol'] = (
        f'<circle cx="32" cy="32" r="13" fill="none" stroke="currentColor" '
        f'stroke-width="{t}"/>'
        f'<path d="{rayos_sol()}" fill="currentColor"/>')
    ICONOS['nube'] = (
        f'<path d="{nube(dy=0)}" fill="none" stroke="currentColor" stroke-width="{t}" '
        f'stroke-linecap="round"/>')
    ICONOS['lluvia'] = (
        f'<path d="{nube(dy=-10)}" fill="none" stroke="currentColor" stroke-width="{t}" '
        f'stroke-linecap="round"/>'
        + ''.join(f'<path d="{gota(x, y)}" fill="currentColor"/>'
                  for x, y in ((20, 45), (32, 50), (44, 45))))
    return ICONOS


def simbolo(nombre):
    if not ICONOS:
        construir()
    return (f'<svg class="icono" viewBox="0 0 64 64" aria-hidden="true">'
            f'{ICONOS[nombre]}</svg>')


if __name__ == '__main__':
    construir()
    for k, v in ICONOS.items():
        print(f'{k}: {len(v)} caracteres')
