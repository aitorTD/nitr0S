#!/usr/bin/env python3
"""Todos los textos que puede enseñar el aparato, para leerlos seguidos: diseno/textos-del-aparato.md.

    python3 herramientas/textos.py

Salen del código: las cadenas entre comillas de las apps, del núcleo y del programa del ESP32,
sin las que no llegan a la pantalla (registros, identificadores, rutas, nombres de ficheros).
Con --fuera enseña lo que se ha dejado fuera, por si algo no debería.
"""
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
FW = RAIZ / "firmware"
DESTINO = RAIZ / "diseno" / "textos-del-aparato.md"

APARTADOS = [
    ("Inicio y pantallas comunes", ["nucleo/lanzador.c", "nucleo/trozos.c", "nucleo/portada.c", "nucleo/render.c", "nucleo/app.h", "nucleo/vista.h"]),
    ("Ajustes", ["apps/estado.c", "nucleo/teclas.c", "nucleo/autonomia.c", "nucleo/maquetas.c"]),
    ("App Store", ["apps/tienda.c"]),
    ("Estadísticas", ["apps/estadisticas.c", "nucleo/diario.c"]),
    ("Test", ["apps/tests.c", "nucleo/repasos.c"]),
    ("Compra", ["apps/listas.c"]),
    ("Recordatorios", ["apps/tareas.c", "nucleo/repetir.c", "nucleo/agenda.c", "nucleo/alarma.c"]),
    ("Noticias", ["apps/noticias.c"]),
    ("Horario", ["apps/horario.c", "nucleo/horario.c"]),
    ("Clima", ["apps/clima.c", "nucleo/clima.c", "nucleo/cielo.c"]),
    ("Pomodoro", ["apps/pomodoro.c", "nucleo/pomodoro.c"]),
    ("Libros", ["apps/libros.c", "nucleo/lectura.c"]),
    ("Calendario", ["apps/calendario.c", "nucleo/calendario.c"]),
    ("Tarjetas", ["apps/tarjetas.c", "apps/estudio.c"]),
    ("Notas", ["apps/notas.c"]),
    ("Teclados", ["nucleo/teclado.c", "nucleo/elegir.c", "apps/completar.c"]),
]
# Datos, no textos: los dibujos, las letras, el diccionario y las notas de cada versión. Y lo
# que solo habla por el cable: el registro, el alta y los nombres de los protocolos.
APARTE = re.compile(r"nucleo/(fuente|palabras|iconos|mar|surcos|patio|menhir|logo|arbitro|fusion|sinc|edicion|banco|vista\.c)|"
                    r"apps/(capturas|cambios)|main/(ajustes|botones|consolapantalla|epub|panel|red|reloj)\.")
# En minúsculas y de una palabra parecen un identificador, y no lo son.
CORTAS = set("de del y no sí hoy ayer mañana en min más enfoque descanso ene feb mar abr may jun jul ago sep oct nov dic".split())
# Y al revés.
NO = {"nitr0Sop", "PSRAM", "SRAM interna", "por casa", "por fuera", "sin versión", "&lt;", "LMXJVSD", "EFMAMJJASOND"}
# Lo que se llama con una cadena que no va a la pantalla.
MUDAS = re.compile(r"\b(ESP_LOG\w+|ESP_ERROR_CHECK\w*|_Static_assert|f?printf|puts|perror|abort_con|assert|strn?cmp|strn?casecmp|"
                   r"strstr|strchr|strrchr|strspn|strcspn|strpbrk|mismo|fopen|mkdir|opendir|xTaskCreate\w*|nvs_\w+|"
                   r"esp_http_client_set_header|anotar_fallo|esp_pm_lock_create|es_etiqueta|cJSON_\w+|heap_\w+)\s*\($")
CADENA = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
ESCAPES = {"n": "\n", "t": "\t", "r": "\r", '"': '"', "\\": "\\", "'": "'", "0": "\0", "a": "\a", "b": "\b", "f": "\f", "v": "\v"}


def sin_comentarios(s):
    """Los comentarios, en blanco y del mismo largo: así las líneas no se mueven."""
    def tapa(m):
        t = m.group(0)
        return t if t[0] in "\"'" else re.sub(r"[^\n]", " ", t)
    return re.sub(r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|//[^\n]*|/\*.*?\*/', tapa, s, flags=re.S)


def limpia(t):
    b = bytearray()
    i = 0
    while i < len(t):
        if t[i] != "\\":
            b += t[i].encode()
            i += 1
        elif m := re.match(r"\\x([0-9a-fA-F]{1,2})|\\([0-7]{1,3})", t[i:]):
            b.append(int(m.group(1), 16) if m.group(1) else int(m.group(2), 8) & 255)
            i += m.end()
        else:
            b += ESCAPES.get(t[i + 1], t[i + 1]).encode()
            i += 2
    return b.decode("utf-8", "replace")


def dentro_de(s, pos):
    """La llamada que tiene abierta el paréntesis más cercano, y los de más afuera."""
    hondo, i = 0, pos - 1
    while i >= 0 and s[i] not in ";{}":
        if s[i] == ")":
            hondo += 1
        elif s[i] == "(":
            if hondo:
                hondo -= 1
            elif MUDAS.search(s[max(0, i - 48):i + 1]):
                return True
        i -= 1
    return False


def se_lee(t):
    """¿Es algo que se lee? No un identificador, un formato suelto ni una ruta."""
    solo = re.sub(r"%[-+0 #]*(?:\*|\d+)?(?:\.(?:\*|\d+))?(?:hh|h|ll|l|z|j|t)?[a-zA-Z%]", "", t)
    if not re.search(r"[A-Za-zÁÉÍÓÚÜÑáéíóúüñ]", solo):
        return False
    if t in NO or len(t) == 1 or re.fullmatch(r"[a-z0-9_.:/%+-]+", t) and t not in CORTAS:
        return False
    if re.fullmatch(r"[A-Z]{12,}.*", t):  # un alfabeto
        return False
    return not re.search(r"^/|https?://|\.(json|bin|pbm|epub|txt|c|h|dat|tmp|idx)$|^[A-Z]{2,8}-?\d{2}$|^[A-Z][A-Za-z]+-[A-Z]|application/|\0", t)


def textos(ruta, fuera):
    s = sin_comentarios(ruta.read_text(encoding="utf-8"))
    vistos = {}
    fin = 0
    for m in CADENA.finditer(s):
        if m.start() < fin:
            continue
        ini, t = m.start(), m.group(1)
        fin = m.end()
        # Las que van pegadas son una sola.
        while n := re.compile(r'\s*"((?:[^"\\\n]|\\.)*)"').match(s, fin):
            t += n.group(1)
            fin = n.end()
        linea = s.count("\n", 0, ini) + 1
        renglon = s[s.rfind("\n", 0, ini) + 1:ini]
        t = limpia(t)
        if not t.strip():
            continue
        if re.match(r"\s*#\s*(include|error|if|pragma)", renglon) or dentro_de(s, ini) or re.search(r"\bETQ\b|\bTAG\b", renglon) or not se_lee(t):
            fuera.append((ruta, linea, t))
            continue
        vistos.setdefault(t, []).append(linea)
    return vistos


def celda(t):
    return t.replace("|", "\\|").replace("\n", " ⏎ ").replace("<", "&lt;")


def main():
    fuera, usados, partes, total = [], set(), [], 0
    todos = [p for d in ("apps", "nucleo", "esp32/nitr0s/main") for p in sorted((FW / d).glob("*.[ch]"))]
    todos = [p for p in todos if not APARTE.search(str(p.relative_to(FW)))]
    puestos = {n for _, ns in APARTADOS for n in ns}
    resto = [str(p.relative_to(FW)) for p in todos if str(p.relative_to(FW)) not in puestos]
    for titulo, nombres in APARTADOS + [("Encendido, tarjeta SD y avisos", resto)]:
        filas = []
        for n in nombres:
            for t, lineas in textos(FW / n, fuera).items():
                filas.append(f"| {celda(t)} | {n}:{', '.join(map(str, lineas))} |")
        if filas:
            total += len(filas)
            partes.append(f"## {titulo}\n\n| Texto | Dónde |\n|---|---|\n" + "\n".join(filas) + "\n")
    if "--fuera" in sys.argv:
        for r, l, t in fuera:
            print(f"{r.relative_to(FW)}:{l}: {t!r}")
        return
    DESTINO.write_text(f"""# Los textos del aparato

<!-- Hecho por herramientas/textos.py: no se toca a mano. -->

Los {total} textos que puede enseñar el firmware, sacados del código con
`python3 herramientas/textos.py`. No se corrige aquí: se corrige en el fichero y la línea que
dice «Dónde», dentro de `firmware/`, y se vuelve a sacar.

`%s`, `%d` y parecidos son huecos: ahí va un nombre, un número o una hora. `⏎` es un salto de
renglón. Los temas nitr0S, Papel, Clásico y Outer Wilds pasan algunos rótulos a mayúsculas. Las
notas de cada versión no están aquí: se escriben en `servidor/internal/versiones/versiones.json`.
Tampoco los códigos de error (`APP-04`, `STORE-01`…), que salen tal cual, ni lo que solo se ve por
el cable.

""" + "\n".join(partes), encoding="utf-8")
    print(f"{total} textos en {DESTINO.relative_to(RAIZ)}")


if __name__ == "__main__":
    main()
