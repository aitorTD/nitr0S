#!/usr/bin/env python3
"""Lo que el panel enseña del aparato: servidor/internal/ajustes/{catalogo.json,capturas/}.

    make -C firmware sim && python3 herramientas/catalogo.py

El catálogo lo dice el propio firmware (firmware/sim/catalogo.c) y las capturas salen del
guion del simulador, una por app y por tema. Hay que volver a hacerlo cuando cambie una ficha
o una de esas pantallas. Con --mirar solo comprueba que el catálogo está al día.
"""
import json
import pathlib
import subprocess
import struct
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor

from capturas import FIRMWARE, PANTALLAS

DESTINO = FIRMWARE.parent / "servidor" / "internal" / "ajustes"
INICIO = "13-inicio"


def png(pbm):
    """El mismo punto por punto, a un bit. En PBM 1 es negro y en PNG es blanco."""
    d = pbm.read_bytes()
    cab, i = [], 0
    while len(cab) < 3:
        j = i
        while d[j] not in b" \n":
            j += 1
        cab.append(d[i:j])
        i = j + 1
    w, h = int(cab[1]), int(cab[2])
    paso = (w + 7) // 8
    filas = b"".join(b"\0" + bytes(255 - b for b in d[i + y * paso:i + (y + 1) * paso]) for y in range(h))

    def trozo(que, b):
        return struct.pack(">I", len(b)) + que + b + struct.pack(">I", zlib.crc32(que + b))

    return (b"\x89PNG\r\n\x1a\n" + trozo(b"IHDR", struct.pack(">IIBBBBB", w, h, 1, 0, 0, 0, 0)) +
            trozo(b"IDAT", zlib.compress(filas, 9)) + trozo(b"IEND", b""))


def del_tema(t):
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([FIRMWARE / "nitr0sim", d, "-guion", str(t)], cwd=FIRMWARE, check=True, stdout=subprocess.DEVNULL)
        fotos = {"inicio": INICIO, **PANTALLAS}
        return {f"{n}-{t}.png": png(pathlib.Path(d) / f"{f}.pbm") for n, f in fotos.items()}


def main():
    dicho = subprocess.run([FIRMWARE / "nitr0sim", "-catalogo"], check=True, capture_output=True).stdout
    fichero = DESTINO / "catalogo.json"
    if "--mirar" in sys.argv:
        if not fichero.exists() or fichero.read_bytes() != dicho:
            sys.exit("FALLO: el catálogo del panel está viejo; python3 herramientas/catalogo.py")
        print("el catálogo del panel está al día")
        return
    capturas = DESTINO / "capturas"
    capturas.mkdir(parents=True, exist_ok=True)
    fichero.write_bytes(dicho)
    total = 0
    with ThreadPoolExecutor() as p:
        for hechas in p.map(del_tema, range(len(json.loads(dicho)["temas"]))):
            for nombre, b in hechas.items():
                (capturas / nombre).write_bytes(b)
                total += len(b)
    print(f"{total // 1024} kB de capturas")


if __name__ == "__main__":
    main()
