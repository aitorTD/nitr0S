#!/usr/bin/env python3
"""Saca las pantallas de nitr0S de la salida de la consola del aparato.

Mientras no se sepa el mapa de patas del panel, el firmware vuelca el lienzo
por el puerto serie: en bloques para mirarlo de un vistazo, y además el PBM
entero en base64 entre dos marcas. Esto busca esas marcas y escribe un .pbm por
cada pantalla que encuentre.

    herramientas/aparato.sh consola | tee sesion.txt
    herramientas/pantalla.py sesion.txt
    open pantalla-01.pbm          # Vista Previa abre PBM

También lee de la entrada estándar, para verlo en directo:

    herramientas/aparato.sh consola | herramientas/pantalla.py -
"""
import base64
import sys

INICIO = "---8<--- nitr0S pantalla pbm base64"
FIN = "--->8--- fin"


def escribir(trozos, n, prefijo):
    crudo = base64.b64decode("".join(trozos))
    nombre = f"{prefijo}-{n:02d}.pbm"
    with open(nombre, "wb") as f:
        f.write(crudo)
    # La cabecera del PBM dice el tamaño; se repite aquí para que se vea que
    # lo decodificado cuadra con lo que el aparato dijo que mandaba.
    cab = crudo.split(b"\n")[:2]
    print(f"{nombre}: {len(crudo)} bytes, {cab[0].decode()} {cab[1].decode()}")
    return nombre


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    ruta = argv[1]
    prefijo = argv[2] if len(argv) > 2 else "pantalla"

    entrada = sys.stdin if ruta == "-" else open(ruta, "r", errors="replace")
    dentro = False
    trozos = []
    n = 0
    salidas = []
    try:
        for linea in entrada:
            linea = linea.strip()
            if linea.startswith(INICIO):
                # Si ya estábamos dentro, la pantalla anterior se cortó: se
                # tira. Media pantalla decodificada es una imagen rota que
                # parece un fallo del firmware y no lo es.
                if dentro:
                    print("aviso: una pantalla quedó a medias, se descarta", file=sys.stderr)
                dentro, trozos = True, []
                continue
            if linea.startswith(FIN):
                if dentro and trozos:
                    n += 1
                    salidas.append(escribir(trozos, n, prefijo))
                dentro, trozos = False, []
                continue
            if dentro:
                trozos.append(linea)
    finally:
        if entrada is not sys.stdin:
            entrada.close()

    if dentro:
        print("aviso: la última pantalla no llegó entera", file=sys.stderr)
    if not salidas:
        print("no he encontrado ninguna pantalla en esa salida.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
