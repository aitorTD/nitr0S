"""letras — lo que comparten los generadores de letra: qué signos hacen falta, y cómo pasar un
dibujo a bits (el aparato) o a contornos (el panel)."""
import math

SIGNOS = sorted(set(list(range(32, 127)) + [ord(c) for c in
    "¡ª«°·º»¿ÁÉÍÑÓÚÜáéíñóúü—…€ÀÈÌÒÙàèìòùÇçÄËÏÖäëïöâêîôû–‘’“”"]))
CIFRAS = sorted(ord(c) for c in " 0123456789:-—%°")
MINUTOS = sorted(map(ord, "0123456789+"))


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


def hexa(b): return ["    " + "".join(f"0x{v:02X}," for v in b[i:i + 24]) for i in range(0, len(b), 24)]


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
