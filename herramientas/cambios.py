#!/usr/bin/env python3
"""Las notas de cada versión, para el aparato: firmware/apps/cambios.c.

    python3 herramientas/cambios.py

Se escriben una sola vez, en servidor/internal/versiones/versiones.json, que es lo que enseña el
panel. Aquí se copia lo del aparato para que lleve dentro las suyas; las de una versión que aún
no se ha puesto las manda la Pi al publicarla. Con --mirar solo comprueba que están al día y que
la primera es la de VERSION.
"""
import json
import pathlib
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
FUENTE = RAIZ / "servidor" / "internal" / "versiones" / "versiones.json"
DESTINO = RAIZ / "firmware" / "apps" / "cambios.c"
MESES = "ene feb mar abr may jun jul ago sep oct nov dic".split()


def main():
    versiones = json.loads(FUENTE.read_text(encoding="utf-8"))
    numero = (RAIZ / "VERSION").read_text().strip()
    if versiones[0]["version"] != numero:
        sys.exit(f"FALLO: faltan las notas de la {numero} en {FUENTE.relative_to(RAIZ)}")
    c = ["// Hecho por herramientas/cambios.py: no se toca a mano. Ver cambios.h.", '#include "cambios.h"', "",
         "const n0_cambios_t n0_cambios[] = {"]
    for v in versiones:
        if not v["aparato"]:
            continue
        a, m, d = map(int, v["fecha"].split("-"))
        # Lo mismo que Texto en servidor/internal/versiones.
        texto = "\\n".join("· " + x.replace("\\", "\\\\").replace('"', '\\"') for x in v["aparato"])
        c.append(f'    {{"{v["version"]}", "{d} {MESES[m - 1]} {a}",\n     "{texto}"}},')
    c += ["};", "const int n0_cambios_n = (int)(sizeof(n0_cambios) / sizeof(n0_cambios[0]));", ""]
    nuevo = "\n".join(c)
    if "--mirar" in sys.argv:
        if not DESTINO.exists() or DESTINO.read_text(encoding="utf-8") != nuevo:
            sys.exit("FALLO: las notas de las versiones están viejas; python3 herramientas/cambios.py")
        print("las notas de las versiones están al día")
        return
    DESTINO.write_text(nuevo, encoding="utf-8")
    print(f"{len(nuevo.encode())} bytes")


if __name__ == "__main__":
    main()
