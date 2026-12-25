#!/usr/bin/env python3
"""prensa — mete en el firmware lo que pesa y no cambia, comprimido: las letras, los dibujos y las
palabras del teclado.

    pip install zopfli                (sin él vale igual, y sale un cuatro por ciento más grande)
    herramientas/prensa.py            escribe firmware/nucleo/{fuentes,estampas,palabras}_datos.c
    herramientas/prensa.py --mirar    comprueba que son los de firmware/crudo

Lo de firmware/crudo es lo que dejan los generadores (genfuente, gentemas, genlectura, genaviso,
genalhambra, palabras…), tal cual y legible; no se compila. Detrás de cualquiera de ellos va este.
Lo abre en el aparato firmware/nucleo/prensado.c.

El formato es deflate sin cabecera. Los mapas de bits van por columnas de bytes: el primer byte de
cada fila, de arriba abajo, luego el segundo… En una letra lo que se repite es lo de encima.
"""
import pathlib, re, sys, zlib

RAIZ = pathlib.Path(__file__).resolve().parent.parent
CRUDO, NUCLEO = RAIZ / "firmware/crudo", RAIZ / "firmware/nucleo"
TOPE = int(re.search(r"N0_PRENSADO_MAX (\d+)", (NUCLEO / "prensado.h").read_text("utf-8"))[1])
BLOQUE, TIRA = 64, 4096  # las palabras de un bloque y de una tira: palabras.c


def prensar(d):
    d = bytes(d)
    if "--mirar" in sys.argv: return zlib.compress(d, 1)[2:-4]  # se va a volver a abrir
    try:
        from zopfli.zopfli import compress
        return compress(d, numiterations=15, gzip_mode=0)[2:-4]  # sin la cabecera ni la suma de zlib
    except ImportError:
        c = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        return c.compress(d) + c.flush()


def abrir(d): return zlib.decompress(d, -15)


def columnas(b, w, h):
    paso = (w + 7) // 8
    assert len(b) == paso * h
    return bytes(b[y * paso + x] for x in range(paso) for y in range(h))


def tabla(nombre, d):
    return [f"static const uint8_t {nombre}[] = {{"] + ["    " + ",".join(map(str, d[i:i + 32])) + "," for i in range(0, len(d), 32)] + ["};"]


def estampas(que, publicas=True):
    """El C de unos dibujos, {nombre: (w, h, filas)}: las tablas y sus n0_estampa_t."""
    o = [f"static const uint8_t *g_abiertas[{len(que)}];"]
    for i, (n, (w, h, b)) in enumerate(que.items()):
        assert len(b) <= TOPE, n
        d = prensar(columnas(b, w, h))
        o += tabla(f"D_{n}", d)
        o.append(f"{'' if publicas else 'static '}const n0_estampa_t {'n0_estampa_' if publicas else 'E_'}{n} = {{{w}, {h}, {len(d)}, D_{n}, &g_abiertas[{i}]}};")
    return o


# --- Lo que hay en crudo ------------------------------------------------------

def numeros(t): return [int(x, 0) for x in re.findall(r"-?0x[0-9A-Fa-f]+|-?\b\d+\b", re.sub(r"//.*", "", t))]


def octetos(s): return {n: bytes(numeros(b)) for n, b in re.findall(r"const uint8_t (\w+)\[\]\s*=\s*\{(.*?)\};", s, re.S)}


def leer_fuentes():
    """nombre, alto de línea, ascenso, glifos (cp, w, h, xoff, yo, avance) y sus mapas, seguidos."""
    for ruta in sorted(CRUDO.glob("fuente_*.c")):
        s = ruta.read_text("utf-8")
        bits = octetos(s)
        glifos = {n: [numeros(g) for g in re.findall(r"\{([^{}]*)\}", re.sub(r"//.*", "", b))]
                  for n, b in re.findall(r"const n0_glifo_t (\w+)\[\]\s*=\s*\{(.*?)\n\s*\};", s, re.S)}
        for n, b in re.findall(r"const n0_fuente_t (\w+)\s*=\s*\{(.*?)\};", s, re.S):
            _, alto, ascenso, _, g, m = [x.split("=")[-1].strip() for x in re.sub(r"//.*", "", b).split(",") if x.strip()]
            van = 0
            for cp, w, h, *_, off in glifos[g]:
                assert not w * h or off == van, (n, cp)
                van += (w + 7) // 8 * h
            assert van == len(bits[m]) or not van, n
            yield n, int(alto), int(ascenso), [x[:6] for x in glifos[g]], bits[m]


def tripas(glifos, mapas):
    """Una fuente por dentro: cada campo de los glifos seguido, y los mapas. Ver n0_fuente_abrir."""
    d = bytearray()
    for campo in zip(*[(cp & 255, cp >> 8, w, h, x & 255, y & 255, a) for cp, w, h, x, y, a in glifos]):
        d += bytes(campo)
    van = 0
    for _, w, h, *_ in glifos:
        n = (w + 7) // 8 * h
        d += columnas(mapas[van:van + n], w, h)
        van += n
    assert len(d) <= TOPE
    return bytes(d)


def leer_estampas():
    for f in ("estampas_mar.h", "estampas_patio.h"):
        s = (CRUDO / f).read_text("utf-8")
        bits = octetos(s)
        for n, w, h, m in re.findall(r"const \w*estampa_t (?:n0_estampa|E)_(\w+)\s*=\s*\{(\d+), (\d+), (\w+)\}", s):
            yield n, (int(w), int(h), bits[m])


def leer_palabras():
    return [(w, int(z)) for w, z in (l.split() for l in (CRUDO / "palabras.txt").read_text("utf-8").splitlines())]


def comun(a, b):
    """Los octetos con que empiezan las dos, sin partir ninguna letra. Hasta 15, que es una cifra."""
    n = 0
    for x, y in zip(a, b):
        k = len(x.encode())
        if x != y or n + k > 15: break
        n += k
    return n


def tiras(palabras):
    """De cada tira, lo que se usa cada palabra; y luego, de cada una, cuántos octetos son los de la
    de antes (desde '0') y los que cambian, que van todos por encima de '@'. Un cero, y se acabó."""
    for i in range(0, len(palabras), TIRA):
        van = palabras[i:i + TIRA]
        d, antes = bytearray(z for _, z in van), ""
        for j, (w, _) in enumerate(van):
            k = comun(antes, w) if j % BLOQUE else 0
            d += bytes([48 + k]) + w.encode()[k:]
            antes = w
        yield van[0][0], bytes(d) + b"\0"


# --- Lo que se escribe --------------------------------------------------------

DE_AQUI = "// GENERADO por herramientas/prensa.py con lo de firmware/crudo. No se edita a mano."


def fuentes_datos():
    o, tablas, cuantas = [], [], 0
    for n, alto, asc, glifos, mapas in leer_fuentes():
        t = tripas(glifos, mapas)
        d = prensar(t)
        tablas += tabla(f"D_{n[3:]}", d)
        o.append(f"const n0_fuente_t {n} = {{{alto}, {asc}, {len(glifos)}, {len(t)}, {len(d)}, D_{n[3:]}, &g_abiertas[{cuantas}]}};")
        cuantas += 1
    return [DE_AQUI, "// De dónde sale cada letra, en su fichero de allí y en TERCEROS.md.", '#include "fuente.h"', "",
            f"static n0_letras_t g_abiertas[{cuantas}];"] + tablas + o


def estampas_datos():
    return [DE_AQUI, '#include "estampas.h"', ""] + estampas(dict(leer_estampas()))


def palabras_datos():
    p = leer_palabras()
    o, indice = [], []
    for i, (primera, t) in enumerate(tiras(p)):
        d = prensar(t)
        o += tabla(f"T{i}", d)
        indice.append(f'    {{"{primera}", {len(d)}, {len(t)}, T{i}}},')
    return [DE_AQUI, "// Las palabras salen de wordfreq (CC BY-SA 4.0): ver TERCEROS.md.", '#include "palabras.h"', ""] + o + [
        f"const int n0_palabras_n = {len(p)};", f"const n0_pal_tira_t n0_palabras[{len(indice)}] = {{"] + indice + ["};"]


def sin_abrir(c):
    """El C, con las tablas abiertas: para comparar sin que importe con qué se comprimieron."""
    c = re.sub(r"const uint8_t \w+\[\] = \{(.*?)\};", lambda m: repr(abrir(bytes(numeros(m[1])))), c, flags=re.S)
    return re.sub(r"(, )?\b\d+, (?=(?:\d+, )?[DT]_?\w+[,}])", "", c)


def main():
    mal = 0
    for fichero, hacer in (("fuentes_datos.c", fuentes_datos), ("estampas_datos.c", estampas_datos), ("palabras_datos.c", palabras_datos)):
        c = "\n".join(hacer()) + "\n"
        ruta = NUCLEO / fichero
        if "--mirar" in sys.argv:
            if sin_abrir(ruta.read_text("utf-8")) != sin_abrir(c):
                print(f"{fichero} no es lo de firmware/crudo: falta herramientas/prensa.py")
                mal = 1
            continue
        ruta.write_text(c, "utf-8")
        print(fichero, sum(len(numeros(t)) for t in re.findall(r"const uint8_t \w+\[\] = \{(.*?)\};", c, re.S)), "bytes")
    sys.exit(mal)


if __name__ == "__main__":
    main()
