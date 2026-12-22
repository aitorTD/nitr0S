#!/usr/bin/env python3
"""Prepara el localizador del aparato (firmware/esp32/nitr0s/main/faro.h).

    python3 herramientas/localizador.py --ssh usuario@pi --puerto /dev/cu.usbmodem101

La pareja de claves se crea EN LA PI y la privada no sale de ella: quien la tenga puede
ver por dónde ha pasado el aparato. Aquí llega solo la pública, que es lo que emite. Si
ya había una, se usa la misma.
"""
import argparse
import re
import subprocess
import sys

from aprovisionar import Consola

EN_LA_PI = """set -eu
umask 077
mkdir -p "$HOME/.nitr0s-localizador"
cd "$HOME/.nitr0s-localizador"
[ -s clave.pem ] || openssl ecparam -name secp224r1 -genkey -noout -out clave.pem
openssl ec -in clave.pem -pubout -outform DER 2>/dev/null | tail -c 56 | head -c 28 | od -An -v -tx1 | tr -d ' \\n'
"""


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--ssh", required=True, help="usuario@pi")
    p.add_argument("--puerto", required=True)
    a = p.parse_args()

    r = subprocess.run(["ssh", "-o", "BatchMode=yes", "--", a.ssh, "sh -s"], input=EN_LA_PI,
                       capture_output=True, text=True)
    clave = r.stdout.strip()
    if r.returncode or not re.fullmatch("[0-9a-f]{56}", clave):
        sys.exit("la Pi no ha dado la clave: " + r.stderr.strip())

    c = Consola(a.puerto, ver=False)
    try:
        c.reiniciar()
        for espera, dice in (("pulsa cualquier tecla", ""), ("qué cambio", "5"),
                             ("clave pública del localizador", clave)):
            if not c.esperar(espera, 20):
                sys.exit("el aparato no ha preguntado «%s»" % espera)
            c.decir(dice)
        ok = c.esperar("localizador guardado", 5)
    finally:
        c.cerrar()
    print("localizador listo" if ok else "el aparato no la ha aceptado")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
