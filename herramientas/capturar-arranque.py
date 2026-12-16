#!/usr/bin/env python3
# Captura un arranque entero, desde el primer byte.
#
# POR QUÉ EXISTE. `idf.py monitor` es una consola interactiva: se queda abierta
# para siempre esperando teclas y no se le puede decir «dame veinte segundos y
# vuelve». Y lo que hacía falta justo era eso, porque las líneas que importan
# —la causa del arranque, el montón libre, los ajustes guardados, el DNS— se
# imprimen en el primer segundo y cuando te enganchas a mano ya han pasado.
#
# Los primeros diagnósticos de este proyecto se hicieron enganchándose tarde y
# deduciendo el principio. Varias conclusiones de aquello fueron falsas.
#
# QUÉ HACE. Abre el puerto, reinicia el chip por las líneas de control, y lee
# hasta que se acaba el tiempo o el puerto desaparece. Lo segundo pasa siempre
# que el aparato se duerme —un ESP32 en sueño profundo apaga el USB y se
# esfuma del Mac—, y es final de captura normal, no un error.
#
# NO ESCRIBE EN LA FLASH. El reinicio por DTR/RTS es el mismo que hace esptool
# antes de hablar con el chip. Tampoco manda ninguna tecla: la ventana de
# reconfiguración de ajustes dura tres segundos y tiene que vencer sola, o
# cada captura se convertiría en un reaprovisionamiento.
#
# Uso:  python3 herramientas/capturar-arranque.py [segundos] [puerto]
#       (por defecto 25 segundos y el primer /dev/cu.usbmodem* que haya)

import glob
import os
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("falta pyserial. Carga ESP-IDF en esta terminal:\n"
             "       . ~/esp/esp-idf/export.sh")

SEGUNDOS = float(sys.argv[1]) if len(sys.argv) > 1 else 25.0

if len(sys.argv) > 2:
    puerto = sys.argv[2]
else:
    cands = sorted(glob.glob("/dev/cu.usbmodem*"))
    if not cands:
        sys.exit("no hay ningún /dev/cu.usbmodem*. ¿Está enchufado y despierto?\n"
                 "El puerto desaparece mientras duerme: sh herramientas/esperar-puerto.sh")
    puerto = cands[0]

os.makedirs("informes-aparato", exist_ok=True)
destino = os.path.join("informes-aparato", time.strftime("arranque-%Y%m%d-%H%M%S.log"))

print(f"puerto {puerto}, {SEGUNDOS:g} s, copia en {destino}\n", flush=True)

# El baudio da igual en USB-Serial/JTAG —no hay UART de verdad detrás— pero
# pyserial exige uno.
s = serial.Serial(puerto, 115200, timeout=0.1)

# Reinicio. Es la secuencia de esptool para USB-Serial/JTAG: se pasa por (1,1)
# en vez de por (0,0) porque Windows solo propaga DTR al tocar RTS, y dejarlo
# así hace que el mismo script valga en los dos sitios.
s.setDTR(False)
s.setRTS(False)
time.sleep(0.1)
s.setDTR(True)
s.setRTS(False)
time.sleep(0.1)
s.setRTS(True)
s.setDTR(False)
s.setRTS(True)
time.sleep(0.1)
s.setDTR(False)
s.setRTS(False)

fin = time.time() + SEGUNDOS
crudo = bytearray()
with open(destino, "wb") as f:
    while time.time() < fin:
        try:
            trozo = s.read(4096)
        except (OSError, serial.SerialException):
            # El puerto se fue: el aparato se ha dormido. Es un final normal.
            print("\n[el puerto desapareció: el aparato se durmió]", flush=True)
            break
        if trozo:
            crudo += trozo
            f.write(trozo)
            f.flush()
            sys.stdout.write(trozo.decode("utf-8", "replace"))
            sys.stdout.flush()

try:
    s.close()
except Exception:
    pass

if not crudo:
    print("\n[ni un byte. El aparato puede estar dormido, o el reinicio no entró.]")
print(f"\n--- {len(crudo)} bytes, guardados en {destino} ---")
