#!/usr/bin/env python3
"""Busca el mapa de GPIO dentro del firmware de fábrica, sin tocar el aparato.

EL PROBLEMA QUE RESUELVE. nitr0S no se puede escribir sin saber a qué pata va
el panel, la tarjeta y el I2C. El diagnóstico que corre en el aparato encontró
los botones (GPIO5, canal 4 del ADC1) y el mapa de reposo, pero el panel no:
para encontrarlo por observación habría que PONER PATAS COMO SALIDA a ciegas,
y una salida contra otra salida es la única forma realista de romper esta
unidad, que es única.

Esto no toca el aparato. Lee el volcado que ya está hecho y verificado, que es
un fichero en un disco. Si acierta, el viaje siguiente al aparato es a
confirmar, no a buscar.

POR QUÉ PUEDE FUNCIONAR, SI LAS CADENAS NO LO DICEN. Ya se buscaron los
números de pata como texto y no están: se compilan como enteros. Pero un
entero tampoco desaparece. Tres sitios donde sobrevive:

  1. Las DIRECCIONES DE REGISTRO del IO_MUX. Cada pata tiene la suya
     —IO_MUX_GPIOn_REG = 0x60009004 + 4n— y el compilador las carga con `l32r`
     desde un depósito de literales alineado a 4 bytes. Si el firmware
     configura la pata 11 por IO_MUX, el número 0x60009030 está escrito en el
     binario. Esta es la pista fuerte, porque es una dirección concreta y no
     se confunde con otra cosa.

  2. Las ESTRUCTURAS DE CONFIGURACIÓN en .rodata. `spi_bus_config_t` empieza
     por mosi, miso, sclk, quadwp, quadhd: cinco enteros de 32 bits seguidos,
     unos con número de pata y otros a -1. Una ristra así no aparece por
     casualidad.

  3. Las MÁSCARAS de `gpio_config`, que son un uint64 con un bit por pata.
     Es la pista más débil —para una sola pata el compilador no usa literal—
     pero cuando aparece dice varias patas de golpe.

LO QUE ESTO NO ES. No es un desensamblador y no demuestra nada: propone
candidatos ordenados por cuánto se creen. La confirmación es el aparato.

Uso:
    python3 herramientas/mapa-de-patas.py ~/Desktop/nitr0S-respaldo-flash/flash-completa.bin
    python3 herramientas/mapa-de-patas.py --desde 0 app.bin     # un binario suelto

El volcado NO va al repositorio: lleva el firmware de fábrica, las tablas de
forma de onda del panel y la contraseña del WiFi en claro (dossier F-19). Esto
solo imprime números de pata y desplazamientos.
"""

import argparse
import collections
import pathlib
import struct
import sys

# --- Lo que ya se sabe de ESTA unidad ---------------------------------------
#
# Viene del dossier de hardware, medido en el aparato. Sirve para ordenar: un
# candidato que cae en una pata que no existe o que es de la flash es ruido, y
# uno que cae en las ocho que quedaron abiertas es una noticia.

PROHIBIDAS = set(range(26, 38)) | {19, 20} | set(range(22, 26))  # flash/PSRAM, USB, no existen
ALTAS = {0, 11, 12, 13, 17, 18, 21, 38, 39, 43, 44}              # F-30
BAJAS = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 14, 15, 16, 40, 41, 42, 45}
CON_DUENO = {0: "arranque", 43: "UART0 TX", 44: "UART0 RX", 5: "ADC de los botones"}
CANDIDATAS = sorted(ALTAS - set(CON_DUENO))   # 11,12,13,17,18,21,38,39

MAX_GPIO = 45          # el S3 llega a GPIO45 (46 es de solo entrada)
IO_MUX_BASE = 0x60009000   # +0x04 es GPIO0, y de cuatro en cuatro

# La cabecera de una imagen de aplicación de ESP-IDF empieza por este byte.
MAGIC_APP = 0xE9


def nombre_pata(g: int) -> str:
    """Cómo se llama una pata en este aparato, con lo que ya se sabe de ella."""
    if g in CON_DUENO:
        return f"GPIO{g} ({CON_DUENO[g]})"
    if g in PROHIBIDAS:
        return f"GPIO{g} [PROHIBIDA: flash, PSRAM, USB o no existe]"
    if g in ALTAS:
        return f"GPIO{g} [alta en reposo — candidata]"
    if g in BAJAS:
        return f"GPIO{g} [baja en reposo]"
    return f"GPIO{g}"


def puntuar(g: int) -> int:
    """Cuánto vale encontrar esta pata. Las prohibidas restan: si un método
    las propone, el método está dando ruido y conviene verlo."""
    if g in PROHIBIDAS:
        return -10
    if g in CON_DUENO:
        return 0
    if g in ALTAS:
        return 3
    if g in BAJAS:
        return 1
    return 0


# --- 1. Direcciones del IO_MUX ----------------------------------------------

def busca_io_mux(datos: bytes) -> tuple:
    """Cada pata tiene su registro de IO_MUX, y su dirección es un literal.

    Es la pista más fuerte porque 0x60009030 no significa nada más. El
    depósito de literales de Xtensa está alineado a 4, así que se lee de
    cuatro en cuatro y no byte a byte.

    PERO HAY QUE TIRAR LAS TABLAS, y esto no es un detalle: es la diferencia
    entre una pista y un disparate. ESP-IDF lleva dentro `GPIO_PIN_MUX_REG[]`,
    un array con las 46 direcciones seguidas. Encontrarlo y contarlo como
    hallazgo haría decir a este programa que «el firmware configura las 46
    patas», que es verdad de ninguna y suena a respuesta.

    Se reconoce por la forma: desplazamientos consecutivos de cuatro en cuatro
    con el número de pata subiendo de uno en uno. Lo que queda después —un
    literal SUELTO— sí es código que nombra UNA pata.

    Devuelve (sueltos, tablas) para poder enseñar las dos cosas: las tablas
    descartadas se dicen, no se esconden, porque saber que estaban es parte de
    entender por qué lo demás vale.
    """
    validas = {IO_MUX_BASE + 4 + 4 * g: g for g in range(MAX_GPIO + 1)}
    hits = []
    for off in range(0, len(datos) - 3, 4):
        v = struct.unpack_from("<I", datos, off)[0]
        g = validas.get(v)
        if g is not None:
            hits.append((off, g))

    # Partir en tramos: consecutivos en memoria Y consecutivos en número.
    tablas, sueltos = [], []
    i = 0
    while i < len(hits):
        j = i + 1
        while (j < len(hits)
               and hits[j][0] == hits[j - 1][0] + 4
               and hits[j][1] == hits[j - 1][1] + 1):
            j += 1
        tramo = hits[i:j]
        # Ocho seguidas ya no son casualidad: es una tabla.
        (tablas if len(tramo) >= 8 else sueltos).extend([tramo] if len(tramo) >= 8 else tramo)
        i = j

    por_pata = collections.defaultdict(list)
    for off, g in sueltos:
        por_pata[g].append(off)
    return por_pata, tablas


# --- 2. Estructuras de configuración en .rodata -----------------------------

def es_numero_de_pata(v: int) -> bool:
    """Lo que cabe en un campo `*_io_num`: una pata, o -1 para «no la uso»."""
    return v == -1 or 0 <= v <= MAX_GPIO


def busca_estructuras(datos: bytes, largo_min: int = 5) -> list:
    """Ristras de enteros de 32 bits que parecen una configuración de patas.

    `spi_bus_config_t` empieza por mosi, miso, sclk, quadwp, quadhd; el de
    la tarjeta y el del panel tienen la misma forma. Se pide al menos una
    pata de verdad y al menos un -1, porque una ristra de ceros o de cincos
    seguidos es cualquier cosa menos esto.
    """
    hallazgos = []
    n = len(datos) // 4
    i = 0
    while i < n:
        j = i
        while j < n:
            v = struct.unpack_from("<i", datos, j * 4)[0]
            if not es_numero_de_pata(v):
                break
            j += 1
        largo = j - i
        if largo >= largo_min:
            vals = [struct.unpack_from("<i", datos, k * 4)[0] for k in range(i, j)]
            patas = [v for v in vals if v >= 0]
            distintas = {v for v in patas}
            # Pide variedad DE VERDAD, y la primera versión no la pedía: con
            # «al menos dos valores distintos» contando el cero, una ristra
            # como [0, -1, 0, 0, 0, 1] pasaba el filtro y no es nada. Un cero
            # es una pata válida (GPIO0) pero también es el relleno más común
            # del mundo, así que no cuenta para la variedad.
            no_triviales = {v for v in patas if v > 0}
            if -1 in vals and len(no_triviales) >= 2:
                hallazgos.append((i * 4, vals))
        i = max(j, i + 1)
    return hallazgos


# --- 3. Máscaras de gpio_config ---------------------------------------------

def busca_mascaras(datos: bytes) -> list:
    """Un uint64 con un bit por pata, como el que recibe `gpio_config`.

    La pista más débil de las tres, y se dice: para una sola pata el
    compilador no gasta literal, y las dos mitades del valor de 64 bits
    pueden acabar separadas en el depósito. Cuando aparece entera, dice
    varias patas de golpe, que es justo lo que interesa.
    """
    fuera = 0
    for g in PROHIBIDAS:
        fuera |= 1 << g
    hallazgos = []
    for off in range(0, len(datos) - 7, 4):
        v = struct.unpack_from("<Q", datos, off)[0]
        if v == 0 or v >> (MAX_GPIO + 1):
            continue
        if v & fuera:
            continue              # una máscara con la flash dentro no es una máscara
        bits = [g for g in range(MAX_GPIO + 1) if v >> g & 1]
        if not 2 <= len(bits) <= 8:
            continue
        # Y solo si toca al menos dos de las que siguen abiertas. Sin este
        # filtro salían ochenta «máscaras plausibles» que eran datos
        # cualesquiera leídos como un entero de 64 bits: ruido con formato de
        # hallazgo, que es la peor clase de salida que puede dar un
        # instrumento.
        if sum(1 for g in bits if g in CANDIDATAS) < 2:
            continue
        hallazgos.append((off, bits))
    return hallazgos


# --- El volcado -------------------------------------------------------------

def recorta(datos: bytes, desde: int, tam: int | None) -> bytes:
    if desde >= len(datos):
        raise SystemExit(f"el fichero mide {len(datos)} bytes y pides desde {desde:#x}")
    fin = len(datos) if tam is None else min(len(datos), desde + tam)
    return datos[desde:fin]


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("fichero", help="el volcado de la flash, o un binario de aplicación")
    p.add_argument("--desde", type=lambda s: int(s, 0), default=None,
                   help="desplazamiento donde empieza la aplicación (por defecto 0x10000, "
                        "que es app0 en la tabla de fábrica)")
    p.add_argument("--tam", type=lambda s: int(s, 0), default=None)
    p.add_argument("--todo", action="store_true",
                   help="enseña también lo que cae en patas prohibidas, que sirve "
                        "para ver cuánto ruido da cada método")
    args = p.parse_args()

    crudo = pathlib.Path(args.fichero).read_bytes()
    desde = args.desde
    if desde is None:
        # Un volcado de 16 MB trae la tabla de particiones y las dos ranuras;
        # un .bin suelto empieza en su propia cabecera. Se distingue mirando.
        desde = 0x10000 if len(crudo) > 0x100000 and crudo[0] != MAGIC_APP else 0
    datos = recorta(crudo, desde, args.tam)

    print(f"fichero: {args.fichero}")
    print(f"  {len(crudo)} bytes; se analiza desde {desde:#x}, {len(datos)} bytes")
    if datos[:1] and datos[0] == MAGIC_APP:
        print("  empieza por 0xE9: es una imagen de aplicación de ESP-IDF")
    else:
        print("  NO empieza por 0xE9. Puede que --desde esté mal.")

    # --- 1 ---
    print("\n== 1. Direcciones de registro del IO_MUX (la pista fuerte) ==")
    io, tablas = busca_io_mux(datos)
    if tablas:
        print(f"  (descartadas {len(tablas)} tablas de direcciones seguidas, que las")
        print("   trae ESP-IDF y no dicen qué usa este firmware:")
        for t in tablas:
            print(f"     {desde + t[0][0]:#010x}  GPIO{t[0][1]}..GPIO{t[-1][1]}, {len(t)} entradas")
        print("  )")
    if not io:
        print("  ningún literal SUELTO. El firmware no configura patas por dirección")
        print("  literal de")
        print("  IO_MUX, o lo hace con la base más un índice calculado. No descarta")
        print("  nada: solo quiere decir que este método no sirve aquí.")
    else:
        for g in sorted(io, key=lambda g: (-puntuar(g), g)):
            if not args.todo and g in PROHIBIDAS:
                continue
            offs = io[g]
            muestra = ", ".join(f"{desde + o:#x}" for o in offs[:4])
            mas = f" (+{len(offs) - 4})" if len(offs) > 4 else ""
            print(f"  {nombre_pata(g):52s} {len(offs):3d}x  en {muestra}{mas}")

    # --- 2 ---
    print("\n== 2. Estructuras que parecen configuración de patas ==")
    estr = busca_estructuras(datos)
    # Ordenadas por cuántas patas candidatas tocan: lo que cae en las ocho
    # abiertas es lo que interesa, y lo demás es casi siempre un array de
    # enteros pequeños que pasaba por ahí.
    def interes(h):
        _, vals = h
        return sum(puntuar(v) for v in vals if v >= 0)
    estr.sort(key=interes, reverse=True)
    utiles = [h for h in estr if interes(h) > 0]
    print(f"  {len(estr)} ristras; {len(utiles)} tocan patas que siguen abiertas")
    for off, vals in (estr if args.todo else utiles)[:25]:
        pintado = ", ".join("—" if v < 0 else str(v) for v in vals)
        print(f"  {desde + off:#010x}: [{pintado}]")

    # --- 3 ---
    print("\n== 3. Máscaras de gpio_config (la pista débil) ==")
    masc = busca_mascaras(datos)
    cuenta = collections.Counter()
    for _, bits in masc:
        for g in bits:
            cuenta[g] += 1
    print(f"  {len(masc)} máscaras plausibles")
    for off, bits in masc[:15]:
        print(f"  {desde + off:#010x}: " + ", ".join(f"GPIO{g}" for g in bits))

    # --- El resumen, que es para lo que se abre esto ---
    print("\n== En qué queda ==")
    # Los votos salen SOLO de los dos métodos fuertes. Las máscaras no votan,
    # y es a propósito: en una prueba contra un binario que no configura
    # ninguna pata concreta, las máscaras solas producían un ranking con dos
    # patas arriba. Un instrumento que da un ganador cuando no hay nada que
    # ganar es peor que uno que calla, porque el ganador se cree.
    votos = collections.Counter()
    for g, offs in io.items():
        if g not in PROHIBIDAS:
            votos[g] += 3 * min(len(offs), 5)
    for _, vals in estr:
        for v in vals:
            if v >= 0 and v not in PROHIBIDAS:
                votos[v] += 2

    abiertas = [(g, v) for g, v in votos.items() if g in CANDIDATAS and v > 0]
    abiertas.sort(key=lambda x: -x[1])
    if abiertas:
        print("  De las ocho patas que seguían abiertas, las más nombradas por")
        print("  los dos métodos fuertes:")
        for g, v in abiertas:
            print(f"    GPIO{g:<3d} {v:4d} puntos")
        print("\n  Eso NO dice a qué va cada una. Dice dónde mirar en el")
        print("  desensamblado, y qué confirmar primero en el aparato.")
    else:
        print("  NADA. Ninguna de las ocho candidatas aparece por los dos caminos")
        print("  que valen. Si arriba hay máscaras, no cuentan solas: en una prueba")
        print("  contra un binario que no configura ninguna pata concreta, ese")
        print("  método solo también sacaba ocho «máscaras plausibles».")
        print("")
        print("  Entonces el camino es el desensamblado de verdad, con el")
        print("  toolchain de ESP-IDF, buscando las llamadas a gpio_config y a")
        print("  esp_rom_gpio_connect_out_signal:")
        print("    xtensa-esp32s3-elf-objdump -D -b binary -m xtensa \\")
        print(f"        --adjust-vma=0x42000000 {args.fichero} | less")
    return 0


if __name__ == "__main__":
    sys.exit(main())
