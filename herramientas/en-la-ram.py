#!/usr/bin/env python3
"""¿Vive en la flash algo de lo que usa relevo_copiar() mientras pisa la flash?

Sigue desde pisar() todas las llamadas directas y mira cada dirección que cargan. Lo que
el driver de la flash llama por punteros lo saca de sus tablas (TABLAS). El
emulador NO caza esto: su caché es una copia y sigue sirviendo la versión vieja. En el
aparato sería un cuelgue con la imagen a medio escribir.

    herramientas/en-la-ram.py build/nitr0s.elf
"""
import re
import subprocess
import sys

RAIZ = "pisar"
# Solo se llega a ellas por un camino de error. El del driver, además, saltaría antes, en el
# ensayo a ciegas de relevo.c.
PERDIDAS = {"esp_log", "__assert_func", "abort", "_esp_error_check_failed", "esp_system_abort", "panic_abort"}


TABLAS = re.compile(r"esp_flash_(noos_functions|api_funcs_patched|default_host|chip_[a-z_]+)$")


def punteros(pre, elf):
    """[(tabla, dirección)] de todo lo que apunta a código en las tablas del driver."""
    mem = {}
    for l in subprocess.check_output([pre + "objdump", "-s", "-j", ".dram0.data", elf], text=True).splitlines():
        m = re.match(r" ([0-9a-f]{8}) ((?:[0-9a-f]{8} ){1,4})", l)
        if m:
            for k, w in enumerate(m[2].split()):
                mem[int(m[1], 16) + 4 * k] = int.from_bytes(bytes.fromhex(w), "little")
    sale = []
    for l in subprocess.check_output([pre + "nm", "-S", elf], text=True).splitlines():
        p = l.split()
        if len(p) == 4 and TABLAS.match(p[3]):
            a, n = int(p[0], 16), int(p[1], 16)
            sale += [(p[3], mem[x]) for x in range(a, a + n, 4) if 0x40000000 <= mem.get(x, 0) < 0x44000000]
    return sale


def en_flash(a):
    # El principio justo de la ventana es la constante con la que se hacen cuentas.
    return 0x42000000 <= a < 0x44000000 or 0x3C000000 < a < 0x3E000000


def main(elf):
    pre = "xtensa-esp32s3-elf-"
    simbolos = {}
    for l in subprocess.check_output([pre + "nm", "-n", elf], text=True).splitlines():
        p = l.split()
        if len(p) == 3:
            simbolos.setdefault(int(p[0], 16), []).append(p[2])
    texto = subprocess.check_output([pre + "objdump", "-d", "-j", ".iram0.text", elf], text=True)
    cuerpos, actual = {}, None
    for l in texto.splitlines():
        m = re.match(r"([0-9a-f]+) <(.+)>:$", l)
        if m:
            actual = cuerpos.setdefault(m[2], [])
        elif actual is not None:
            actual.append(l)
    if RAIZ not in cuerpos:
        sys.exit(f"{RAIZ}() no está en la IRAM")
    vistas, cola, malas = {RAIZ: None}, [RAIZ], []
    for t, d in punteros(pre, elf):
        for n in simbolos.get(d, ["?"]):
            if en_flash(d) and (t, d, n) not in malas:
                malas.append((t, d, n))
            if n in cuerpos and n not in vistas:
                vistas[n] = t
                cola.append(n)
    if len(vistas) == 1:
        sys.exit("no encuentro las tablas del driver de la flash")
    while cola:
        f = cola.pop()
        lineas = cuerpos.get(f, [])
        for i, l in enumerate(lineas):
            m = re.search(r"\b(?:call\d+|j|l32r)\b.*?([0-9a-f]{8}) <", l)
            if not m:
                continue
            a = int(m[1], 16)
            v = re.search(r"\(([0-9a-f]{6,8}) <", l) if "l32r" in l else None
            for d in ([int(v[1], 16)] if v else [] if "l32r" in l else [a]):
                nombres = simbolos.get(d, [])
                if PERDIDAS & set(nombres):
                    continue
                # Las cadenas que se le van a dar a un assert no se leen si no salta.
                if en_flash(d) and v and any(p in q for q in lineas[i:i + 9] for p in PERDIDAS):
                    continue
                if en_flash(d):
                    malas.append((f, d, nombres[0] if nombres else "?"))
                for n in nombres:
                    if n in cuerpos and n not in vistas:
                        vistas[n] = f
                        cola.append(n)
    for f, d, n in malas:
        camino, p = [f], vistas.get(f)
        while p:
            camino.append(p)
            p = vistas.get(p)
        print(f"EN LA FLASH: {n} (0x{d:08x}), desde {' < '.join(camino)}")
    if malas:
        sys.exit(1)
    print(f"en la RAM: {len(vistas)} funciones seguidas desde {RAIZ}(), ninguna toca la flash")


main(sys.argv[1])
