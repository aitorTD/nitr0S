#!/usr/bin/env python3
"""Las capturas de las fichas de la App Store: firmware/apps/capturas.c.

    make -C firmware sim && python3 herramientas/capturas.py

Recorre el guion del simulador, coge una pantalla de cada app, la deja a la mitad y la aprieta
como cuenta firmware/apps/capturas.h. Hay que volver a hacerlas cuando esa pantalla cambie.
"""
import pathlib
import subprocess
import tempfile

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
    "estadisticas": "91b-lectura-semana",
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


def apretar(d):
    out, i = bytearray(), 0
    while i < len(d):
        n = 1
        while i + n < len(d) and n < 128 and d[i + n] == d[i]:
            n += 1
        if n > 1:
            out += bytes([0x80 | n - 1, d[i]])
            i += n
            continue
        j = i + 1
        while j < len(d) and j - i < 128 and not (j + 1 < len(d) and d[j] == d[j + 1]):
            j += 1
        out += bytes([j - i - 1]) + d[i:j]
        i = j
    return bytes(out)


def main():
    c = ["// Hecho por herramientas/capturas.py: no se toca a mano. Ver capturas.h.",
         '#include "capturas.h"', "", "#include <stddef.h>", "#include <string.h>", ""]
    total = 0
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([FIRMWARE / "nitr0sim", t, "-guion"], cwd=FIRMWARE, check=True, stdout=subprocess.DEVNULL)
        for app, foto in PANTALLAS.items():
            d = apretar(mitad(pathlib.Path(t) / f"{foto}.pbm"))
            total += len(d)
            c.append(f"static const uint8_t {app}[] = {{")
            c += ["    " + ",".join(map(str, d[i:i + 32])) + "," for i in range(0, len(d), 32)]
            c.append("};")
    c += ["", "const uint8_t *n0_captura(const char *app_id) {",
          "    static const struct { const char *id; const uint8_t *d; } C[] = {"]
    c += [f'        {{"{a}", {a}}},' for a in PANTALLAS]
    c += ["    };", "    for (size_t i = 0; app_id && i < sizeof(C) / sizeof(C[0]); i++)",
          "        if (!strcmp(C[i].id, app_id)) return C[i].d;", "    return NULL;", "}", ""]
    (FIRMWARE / "apps" / "capturas.c").write_text("\n".join(c), encoding="utf-8")
    print(f"{len(PANTALLAS)} capturas, {total} bytes")


if __name__ == "__main__":
    main()
