#!/usr/bin/env python3
"""Escucha el puerto serie y enseña solo lo que importa de los botones.

Por qué existe, en vez de un `miniterm | grep`: miniterm necesita una
terminal de verdad —tiene un hilo que lee del teclado— y cuando se lanza sin
TTY se muere al instante sin decir por qué. Eso hace imposible escuchar los
botones desde cualquier sitio que no sea una persona delante del teclado.

Y hay una segunda razón, que es la que de verdad obligaba: EL APARATO SE
DUERME. nitr0S hace su trabajo en unos nueve segundos y se va a sueño
profundo, y un ESP32 dormido apaga el USB y desaparece del Mac. Un lector que
se rinda cuando el puerto desaparece dura nueve segundos. Este reabre.

    herramientas/escuchar-botones.py /dev/cu.usbmodem101 [segundos]
"""

import sys
import time

try:
    import serial
except ImportError:
    sys.exit("falta pyserial. Carga ESP-IDF en esta terminal:\n"
             "  . ~/esp/esp-idf/export.sh")

# Lo que se deja pasar. Las dos primeras son el experimento; la tercera es el
# arranque, que lleva la versión y dice qué firmware está puesto de verdad;
# las dos últimas son el botón de encendido, que es lo que no está
# comprobado que el MCU llegue a ver.
INTERESA = ("patas:", "botones:", "arranque", "apagando", "encendido")


def interesa(linea):
    bajo = linea.lower()
    return any(p in bajo for p in INTERESA)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    puerto = sys.argv[1]
    segundos = float(sys.argv[2]) if len(sys.argv) > 2 else 600.0
    fin = time.time() + segundos
    abierto = False

    while time.time() < fin:
        try:
            s = serial.Serial(puerto, 115200, timeout=0.2)
        except Exception:
            # El puerto no está: el aparato duerme. Se espera y se reintenta,
            # sin ruido, porque esto va a pasar muchas veces.
            if abierto:
                print("-- el aparato se durmió; esperando a que vuelva --",
                      flush=True)
                abierto = False
            time.sleep(0.5)
            continue

        abierto = True
        print("-- conectado a %s --" % puerto, flush=True)
        resto = b""
        try:
            while time.time() < fin:
                trozo = s.read(4096)
                if trozo:
                    resto += trozo
                    while b"\n" in resto:
                        cruda, resto = resto.split(b"\n", 1)
                        linea = cruda.decode("utf-8", "replace").rstrip("\r")
                        if interesa(linea):
                            print(linea, flush=True)
        except Exception:
            pass
        finally:
            try:
                s.close()
            except Exception:
                pass


if __name__ == "__main__":
    main()
