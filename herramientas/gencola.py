#!/usr/bin/env python3
"""La cola de la ballena de noche, para el final de la web en el teléfono: web/publico/img/cola.png.

En el aparato la ballena no cabe y se corta en el borde. El dibujo entero solo está en pequeño (el del
inicio): de ahí sale el contorno, y se le da el trazo de la de noche. Necesita Pillow.
Con `-prueba salida.png` deja la ballena entera, para mirarla."""
import math
import random
import re
import sys
from pathlib import Path
from statistics import median

from PIL import Image, ImageFilter

RAIZ = Path(__file__).resolve().parent.parent
DIBUJOS = (RAIZ / 'firmware/nucleo/mar_dibujos.h').read_text()


def estampa(nombre):
    datos = re.search(nombre + r'_bits\[\] = \{(.*?)\};', DIBUJOS, re.S).group(1)
    b = bytes(int(x, 0) for x in datos.replace('\n', '').split(',') if x.strip())
    w, h = map(int, re.search(rf'n0_estampa_{nombre} = \{{(\d+), (\d+)', DIBUJOS).groups())
    return Image.frombytes('1', (w, h), b).convert('L')


def lomo(im):
    p = im.load()
    return [next((y for y in range(im.height) if p[x, y]), 0) for x in range(im.width)]


chica, noche = estampa('ballena'), estampa('ballena_noche')
W, H = noche.size

# A qué escala y en qué sitio cae la pequeña sobre la de noche: donde casan los dos lomos.
a, b = lomo(chica), lomo(noche)
mejor = (1e9,)
for i in range(80):
    s = 1.9 + i * .005
    for j in range(70):
        ox = -10 + j * .5
        d = []
        for x in range(40, W, 6):
            u = (x - ox) / s
            k = int(u)
            if not 1 <= k < 250:
                break
            d.append(b[x] - (a[k] + (a[k + 1] - a[k]) * (u - k)) * s)
        else:
            m = median(d)
            mejor = min(mejor, (sum(min(9, abs(v - m)) for v in d) / len(d), s, ox, m))
error, s, ox, oy = mejor
print(f'escala {s:.3f}, en {ox:.1f}, {oy:.1f}; se aparta {error:.2f} puntos', file=sys.stderr)

ANCHO = int(ox + chica.width * s) + 6
grande = chica.transform((ANCHO * 2, H * 2), Image.AFFINE, (.5 / s, 0, -ox / s, 0, .5 / s, -oy / s), Image.BICUBIC)
m = grande.filter(ImageFilter.GaussianBlur(3.2)).resize((ANCHO, H), Image.BOX).load()


def masa(x, y):
    return 0 <= x < ANCHO and 0 <= y < H and m[x, y] > 127


random.seed(7)
ABRE = int(ox + 252 * s)  # donde el cuerpo se abre en la cola
cola = Image.new('1', (ANCHO - W, H))
q = cola.load()


def punto(x, y):
    if W <= x < ANCHO and 0 <= y < H:
        q[x - W, y] = 1


for x in range(W - 2, ANCHO):
    ys = [y for y in range(H) if masa(x, y)]
    techo = 0
    for y in ys:
        if not masa(x, y - 1):
            techo = y
        if random.random() < .5 * math.exp((techo - y) / 24):
            punto(x, y)
        if all(masa(*v) for v in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))):
            continue
        # El vientre, a rayas, como en la de noche; lo demás, de un trazo.
        if y > (ys[0] + ys[-1]) / 2 and x < ABRE:
            if x % 7 < 4:
                punto(x, y)
        else:
            for v in ((x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)):
                punto(*v)
if '-prueba' in sys.argv:
    t = Image.new('1', (ANCHO, H))
    t.paste(noche.convert('1'), (0, 0))
    t.paste(cola, (W, 0))
    t.resize((ANCHO * 2, H * 2)).save(sys.argv[-1])
else:
    cola.save(RAIZ / 'web/publico/img/cola.png', optimize=True)
print('cola', cola.size, file=sys.stderr)
