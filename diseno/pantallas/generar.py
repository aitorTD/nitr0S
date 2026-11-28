#!/usr/bin/env python3
"""Regenera TODAS las imágenes de las propuestas de pantalla.

    python3 generar.py

Antes, una vez, hay que dejar las tres tipografías en esta carpeta. Son de
Google Fonts y las tres son OFL; no se versionan porque son 960 KB:

    for f in "Geist+Pixel:GeistPixel" "Cantata+One:CantataOne" "Michroma:Michroma"; do
        fam=${f%%:*}; out=${f##*:}
        url=$(curl -s -A Mozilla "https://fonts.googleapis.com/css2?family=$fam" \\
              | grep -o 'https://fonts.gstatic.com[^)]*')
        curl -s -o "$out.ttf" "$url"
    done
"""
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)

import render    # pantalla 01, arranque          # noqa: E402
import inicio    # pantalla 02, inicio            # noqa: E402

PANTALLAS = (
    ('01 arranque', render),
    ('02 inicio', inicio),
)

if __name__ == '__main__':
    faltan = [f for f in ('GeistPixel.ttf', 'CantataOne.ttf', 'Michroma.ttf')
              if not os.path.exists(os.path.join(AQUI, f))]
    if faltan:
        print('faltan las tipografías:', ', '.join(faltan))
        print('las instrucciones están arriba del todo de este fichero')
        raise SystemExit(1)
    for nombre, modulo in PANTALLAS:
        print(f'— {nombre}')
        modulo.generar()
