#!/usr/bin/env python3
"""Fabrica el otadata que elige qué ranura arranca.

Es la pieza que convierte «he escrito nitr0S en app1» en «el aparato arranca
nitr0S», y también la marcha atrás: volver a app0 es escribir el otadata de
fábrica, que son 8 KB guardados del volcado.

POR QUÉ ESTO NO ES ADIVINAR. El formato de otadata no está documentado como
contrato, así que la fórmula del CRC se COMPRUEBA contra los dos valores
reales leídos del aparato del autor antes de generar nada. Si algún día deja
de coincidir, este programa se niega a escribir en vez de producir un fichero
que el gestor de arranque rechazaría —o, peor, aceptaría a medias—.

Uso:
    python3 herramientas/otadata.py 1 > otadata-app1.bin
    esptool --port <puerto> write-flash 0xe000 otadata-app1.bin

Para volver a fábrica NO se usa esto: se escribe el otadata.bin del respaldo,
que es el estado original byte a byte.
"""

import struct
import sys
import zlib

# Leídos del Xteink X4 Classic del autor el 2026-12-15 (dossier F-27). Son la
# prueba de que la fórmula es la correcta: si reproduce estos dos, reproduce
# los demás.
REALES = [(3, 0xED4A5011), (2, 0x55F63774)]

# El estado que fábrica escribe en sus dos copias: ESP_OTA_IMG_VALID.
#
# Se puso a mano tras MIRAR el otadata real, no de memoria. El primer intento
# dejaba el campo a 0xffffffff («sin definir»), que con el rollback desactivado
# también habría arrancado —pero habría arrancado por suerte, y si algún día se
# activa el rollback, una imagen «sin definir» pide confirmación o se deshace.
# Igual que fábrica es la opción que no depende de una opción de compilación.
IMG_VALID = 0x00000002

SECTOR = 0x1000


def crc_de(seq: int) -> int:
    """El CRC que el gestor de arranque espera: CRC-32 del campo seq, con el
    acumulador iniciado a todo unos."""
    return zlib.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF


def comprobar() -> None:
    for seq, esperado in REALES:
        visto = crc_de(seq)
        if visto != esperado:
            raise SystemExit(
                f"La fórmula del CRC ya no reproduce lo que hay en el aparato:\n"
                f"  seq={seq}: se esperaba {esperado:#010x} y sale {visto:#010x}\n"
                f"No se escribe nada. Un otadata mal hecho deja el aparato sin\n"
                f"arrancar, y arreglarlo exige el puerto serie que quizá no tengas\n"
                f"a mano cuando pase."
            )


def otadata(ranura: int) -> bytes:
    # El gestor de arranque elige la secuencia MÁS ALTA de las válidas, y la
    # ranura sale de (seq - 1) % 2. Para app0 hace falta impar; para app1, par.
    # Se usa 3 o 4 porque la unidad venía en 3: hay que superarla.
    seq = 3 if ranura == 0 else 4
    entrada = (
        struct.pack("<I", seq)        # secuencia
        + b"\xff" * 20                # etiqueta, sin usar
        + struct.pack("<I", IMG_VALID)   # estado
        + struct.pack("<I", crc_de(seq))
    )
    assert len(entrada) == 32
    # Solo la primera copia lleva datos. La segunda se deja a 0xff —en blanco—
    # porque el gestor se queda con la mayor de las válidas y una basta; dejar
    # dos distintas es dar pie a que una futura escritura parcial gane.
    return entrada + b"\xff" * (SECTOR - 32) + b"\xff" * SECTOR


def main() -> None:
    if len(sys.argv) != 2 or sys.argv[1] not in ("0", "1"):
        raise SystemExit(__doc__)
    comprobar()
    ranura = int(sys.argv[1])
    datos = otadata(ranura)
    assert len(datos) == 0x2000
    if sys.stdout.isatty():
        raise SystemExit(
            f"otadata para arrancar app{ranura}: {len(datos)} bytes.\n"
            f"Redirígelo a un fichero:\n"
            f"    python3 {sys.argv[0]} {ranura} > otadata-app{ranura}.bin"
        )
    sys.stdout.buffer.write(datos)


if __name__ == "__main__":
    main()
