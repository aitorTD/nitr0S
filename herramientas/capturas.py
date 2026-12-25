#!/usr/bin/env python3
"""Las capturas de las fichas de la App Store: firmware/apps/capturas.c.

    make -C firmware sim && python3 herramientas/capturas.py

Recorre el guion del simulador, coge una pantalla de cada app, la deja a la mitad y la comprime
(prensa.py). Hay que volver a hacerlas cuando esa pantalla cambie.
"""
import pathlib
import subprocess
import tempfile

import prensa

FIRMWARE = pathlib.Path(__file__).resolve().parent.parent / "firmware"
# De cada app, el fotograma del guion que la explica mejor.
PANTALLAS = {
    "tests": "24b-tests-fallada",
    "listas": "03-listas-marca",
    "tareas": "10-tareas-abre",
    "noticias": "42-noticias-titulares",
    "horario": "74-horario-ahora",
    "clima": "48-clima-hoy",
    "pomodoro": "54-pomodoro-a-8-min",
    "libros": "38-libros-leyendo",
    "calendario": "83-calendario-hoy",
    "tarjetas": "93e-reverso-largo",
    "notas": "94c-nota",
}


def pbm(ruta):
    d = ruta.read_bytes()
    cab, i = [], 0
    while len(cab) < 3:
        j = i
        while d[j] not in b" \n":
            j += 1
        cab.append(d[i:j])
        i = j + 1
    w, h = int(cab[1]), int(cab[2])
    paso = (w + 7) // 8
    return w, h, lambda x, y: d[i + y * paso + x // 8] >> (7 - x % 8) & 1


def mitad(ruta):
    """Un punto por cada cuatro, negro si lo son dos: con uno se empasta y con tres se rompe."""
    w, h, p = pbm(ruta)
    out = bytearray()
    for y in range(0, h, 2):
        for x in range(0, w, 16):
            b = 0
            for k in range(8):
                q = x + 2 * k
                b = b << 1 | (p(q, y) + p(q + 1, y) + p(q, y + 1) + p(q + 1, y + 1) >= 2)
            out.append(b)
    return bytes(out)


def main():
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([FIRMWARE / "nitr0sim", t, "-guion"], cwd=FIRMWARE, check=True, stdout=subprocess.DEVNULL)
        que = {app: (240, 400, mitad(pathlib.Path(t) / f"{foto}.pbm")) for app, foto in PANTALLAS.items()}
    c = ["// Hecho por herramientas/capturas.py: no se toca a mano. Ver capturas.h.",
         '#include "capturas.h"', "", "#include <stddef.h>", "#include <string.h>", "", '#include "../nucleo/prensado.h"', ""]
    c += prensa.estampas(que, publicas=False)
    c += ["", "const uint8_t *n0_captura(const char *app_id) {",
          "    static const struct { const char *id; const n0_estampa_t *e; } C[] = {"]
    c += [f'        {{"{a}", &E_{a}}},' for a in PANTALLAS]
    c += ["    };", "    for (size_t i = 0; app_id && i < sizeof(C) / sizeof(C[0]); i++)",
          "        if (!strcmp(C[i].id, app_id)) return n0_estampa_bits(C[i].e);", "    return NULL;", "}", ""]
    (FIRMWARE / "apps" / "capturas.c").write_text("\n".join(c), encoding="utf-8")
    print(f"{len(PANTALLAS)} capturas")


if __name__ == "__main__":
    main()
