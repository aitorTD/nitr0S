#!/usr/bin/python3
"""Dibuja el icono de la página: la S del logo en su cuadro.

    /usr/bin/python3 web/iconos.py

Escribe publico/favicon.ico (16, 32 y 48 px), publico/img/icono.svg y publico/img/icono-apple.png.
Hace falta Pillow. De 48 px para arriba es la S del logo celda a celda, sacada de
firmware/nucleo/fuente_propuesta.c. En una pestaña no cabe, y va la misma letra con menos celdas.
"""
import re
from pathlib import Path

from PIL import Image

WEB = Path(__file__).resolve().parent
TINTA, PAPEL = (13, 17, 16), (226, 231, 226)

CHICA = """
..#####..
.##...##.
##.....##
##.....##
##.......
.###.....
...###...
.....###.
.......##
##.....##
##.....##
.##...##.
..#####..
""".split()


def grande():
    """La S de fuente_propuesta.c, sin el aire de los lados."""
    fuente = (WEB.parent / "firmware/nucleo/fuente_propuesta.c").read_text()
    tabla = fuente[fuente.index("n0_logo_celdas"):]
    filas = [int(h, 16) for h in re.findall(r"0x([0-9A-Fa-f]{4})", tabla)[5 * 19:6 * 19]]
    assert len(filas) == 19
    return ["".join("#" if f & (0x8000 >> c) else "." for c in range(2, 15)) for f in filas]


def dibuja(lado, letra, k):
    im = Image.new("RGB", (lado, lado), TINTA)
    x0, y0 = (lado - len(letra[0]) * k) // 2, (lado - len(letra) * k) // 2
    for f, fila in enumerate(letra):
        for c, celda in enumerate(fila):
            if celda == "#":
                im.paste(PAPEL, (x0 + c * k, y0 + f * k, x0 + (c + 1) * k, y0 + (f + 1) * k))
    return im


def svg():
    """Se da la vuelta con el navegador en oscuro, como el logo de la cabecera."""
    hexa = lambda c: "#%02x%02x%02x" % c
    d = ""
    for f, fila in enumerate(CHICA):
        for m in re.finditer("#+", fila):
            n = m.end() - m.start()
            d += f"M{m.start() + 3.5} {f + 1.5}h{n}v1h-{n}z"
    return (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" shape-rendering="crispEdges">'
        f"<style>rect{{fill:{hexa(TINTA)}}}path{{fill:{hexa(PAPEL)}}}"
        f"@media (prefers-color-scheme:dark){{rect{{fill:{hexa(PAPEL)}}}path{{fill:{hexa(TINTA)}}}}}"
        # A 16 px justos, medio píxel a un lado: centrada caería entre dos.
        "@media (max-width:16px) and (max-resolution:1.5dppx){path{transform:translate(-.5px,-.5px)}}</style>"
        f'<rect width="16" height="16"/><path d="{d}"/></svg>\n'
    )


if __name__ == "__main__":
    s = grande()
    print("\n".join(s))
    tallas = [dibuja(48, s, 2), dibuja(16, CHICA, 1), dibuja(32, CHICA, 2)]
    tallas[0].save(WEB / "publico/favicon.ico", sizes=[(16, 16), (32, 32), (48, 48)], append_images=tallas[1:])
    dibuja(180, s, 7).save(WEB / "publico/img/icono-apple.png", optimize=True)
    (WEB / "publico/img/icono.svg").write_text(svg())
