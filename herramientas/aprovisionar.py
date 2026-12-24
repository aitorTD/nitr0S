#!/usr/bin/env python3
"""aprovisionar.py — da de alta el aparato en el servidor y le mete el secreto.

POR QUÉ EXISTE. El 19-12-2026 el aparato habló por primera vez con el servidor
de casa y contestó «no autorizado (HTTP 401)», que es lo que da un servidor que
no conoce al aparato. Darlo de alta genera un secreto NUEVO, y meterlo en el
aparato son tres pasos que hay que encadenar sin equivocarse: correr `nitr0sd
-provision` en el servidor, sacar el `secret_hex` del provision.json, y
teclearlo en la ventana de tres segundos del arranque antes de que se cierre.
Hacerlo a mano es teclear sesenta y cuatro caracteres hexadecimales contra un
reloj, y equivocarse en uno da el mismo 401 de antes sin decir cuál era.

EL SECRETO NO SE IMPRIME. Vive en una variable de este proceso y en la NVS del
aparato, y no pasa por la pantalla, ni por un fichero del Mac, ni por el
portapapeles. El provision.json que escribe el servidor se borra allí mismo.
Esa es la razón de que esto sea un guion y no una lista de comandos para pegar:
una lista de comandos obliga a que el secreto pase por donde se lea.

USO:

    python3 herramientas/aprovisionar.py usuario@192.168.1.50

    python3 herramientas/aprovisionar.py usuario@192.168.1.50 \\
        --url https://192.168.1.50:9443 --puerto /dev/cu.usbmodem101

Hace falta el entorno de ESP-IDF cargado, porque el `python` del sistema no
trae pyserial:

    . $HOME/esp/esp-idf/export.sh

Si el servidor se instaló con despliegue/instalar.sh del 19-12-2026 o posterior,
no pide ninguna contraseña: allí queda un comando `nitr0s-alta` acotado y una
regla de sudoers para él solo. Si no, pedirá la contraseña de sudo del
servidor, porque la base de datos la lee solo el usuario `nitr0s`.
"""

import argparse
import json
import re
import subprocess
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("falta pyserial: carga el entorno de ESP-IDF (. $HOME/esp/esp-idf/export.sh)")

DB = "/var/lib/nitr0s/nitr0s.db"
NITR0SD = "/usr/local/bin/nitr0sd"
ALTA = "/usr/local/sbin/nitr0s-alta"


# CUALQUIER TIRADA LARGA DE HEXADECIMAL SE TAPA ANTES DE IMPRIMIRLA.
#
# El guion nunca imprime el secreto a propósito, pero hay un camino por el que
# podría salir sin que nadie lo imprima: si la consola del aparato hiciera eco
# de lo que recibe, el secreto volvería por el puerto serie dentro del flujo que
# sí se enseña. Hoy no hace eco —fgets sobre el VFS de ESP-IDF no lo hace—, pero
# eso es un detalle de ESP-IDF, no una promesa, y de las que se rompen en
# silencio. Así que se tapa a la salida, que es donde importa.
HEX_LARGO = re.compile(r"[0-9a-fA-F]{32,}")


def sin_secretos(txt):
    return HEX_LARGO.sub("<oculto>", txt)


class Consola:
    """El puerto serie del aparato, con espera por texto.

    Se lee a pelo y no con readline() porque las preguntas de la consola NO
    acaban en salto de línea: «URL del servidor (sin barra final): » deja el
    cursor donde se escribe, así que readline() se quedaría esperando el salto
    que nunca llega y la ventana de tres segundos se cerraría mientras tanto.
    """

    def __init__(self, puerto, ver=True):
        self.s = serial.Serial(puerto, 115200, timeout=1)
        self.buf = ""
        self.ver = ver

    def reiniciar(self):
        self.s.setRTS(True)
        self.s.setDTR(False)
        time.sleep(0.2)
        self.s.setRTS(False)
        time.sleep(0.1)
        self.s.reset_input_buffer()
        self.buf = ""

    def esperar(self, texto, tope):
        t = time.time()
        while time.time() - t < tope:
            n = self.s.in_waiting
            trozo = self.s.read(n if n else 1)
            if not trozo:
                continue
            txt = trozo.decode("utf-8", "replace")
            if self.ver:
                sys.stdout.write(sin_secretos(txt))
                sys.stdout.flush()
            self.buf += txt
            if texto is None:
                continue
            if texto in self.buf:
                return True
        return texto is None

    def decir(self, linea, eco="(...)"):
        """Escribe una línea. `eco` es lo que se enseña en vez de lo escrito."""
        if self.ver:
            sys.stdout.write(eco + "\n")
            sys.stdout.flush()
        self.s.write(linea.encode() + b"\n")
        self.s.flush()

    def cerrar(self):
        self.s.close()


def device_id_del_arranque(c, dado=None):
    """Reinicia y saca el device_id, y dice si el aparato ya está pidiendo uno.

    Devuelve (device_id, sin_identidad). `sin_identidad` es que el aparato ha
    arrancado sin identidad y está pidiéndola ya por la consola, en vez de
    esperar en la ventana de reconfigurar: entonces no hay que pulsar nada ni
    elegir la opción 4, porque la pregunta ya está en pantalla.

    ESE CASO NO ES RARO, ES EL DE UNA EJECUCIÓN QUE SE CORTÓ. Si este guion
    falla entre borrar la identidad y meter la nueva, el aparato se queda sin
    identidad, y entonces ya no dice ningún device_id al arrancar: no hay de
    dónde leerlo y volver a correr esto no bastaría. Por eso existe
    --device-id, y por eso lo primero que se imprime es el número: apuntado,
    una ejecución cortada se reanuda; sin apuntar, hay que inventarse uno y dar
    de alta un aparato nuevo en el servidor.
    """
    print("--- reiniciando para leer el device_id ---")
    c.reiniciar()
    listo = c.esperar("pulsa cualquier tecla", 25)
    pidiendo = "device_id (decimal)" in c.buf
    if not listo and not pidiendo:
        sys.exit("el aparato no llegó ni a la ventana de reconfigurar ni a pedir identidad")

    m = re.search(r"identidad: device_id (\d+)", c.buf)
    if m:
        return int(m.group(1)), False
    if dado:
        print(f"    el aparato no dice ningún device_id; uso el que me has dado: {dado}")
        return dado, pidiendo
    sys.exit(
        "el aparato no dice ningún device_id y no me has dado uno.\n"
        "Si una ejecución anterior se cortó, vuelve a correr esto con\n"
        "  --device-id <el número que se imprimió entonces>"
    )


def dar_de_alta(ssh, device_id, url):
    """Da de alta el aparato en el servidor y devuelve el secreto en hex.

    Corre el alta como el usuario `nitr0s` —la base de datos es suya— y borra
    el provision.json en el servidor nada más leerlo. Lo que vuelve por la
    tubería es el JSON entero y nunca se imprime.
    """
    print(f"--- dando de alta el aparato {device_id} en {ssh} ---")

    # PRIMERO SIN CONTRASEÑA. instalar.sh deja en el servidor el comando
    # `nitr0s-alta` y una regla de sudoers que lo deja correr sin contraseña,
    # acotada a ese comando y sin comodines. Con -n, sudo falla en vez de
    # quedarse esperando en un prompt que nadie va a contestar, que es lo que
    # pasa cuando esto lo lanza algo que no es una persona con un teclado.
    #
    # Y si no está la regla, se pide. No se da por supuesta: un servidor
    # instalado antes del 19-12-2026 no la tiene, y el guion tiene que seguir
    # funcionando ahí.
    sin_clave = f"sudo -n -u nitr0s {ALTA} {device_id}"
    r = subprocess.run(["ssh", "-o", "BatchMode=yes", ssh, sin_clave],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print("    no se puede sin contraseña; te la va a pedir el servidor")
        print("    (para no volver a verla: vuelve a correr despliegue/desplegar.sh)")
        con_clave = (
            f"sudo -u nitr0s {NITR0SD} -db {DB} -provision {device_id} "
            f"-provision-out /tmp -provision-url '{url}' >/dev/null && "
            "sudo cat /tmp/provision.json && sudo rm -f /tmp/provision.json"
        )
        r = subprocess.run(["ssh", "-t", ssh, con_clave], capture_output=True, text=True)
    else:
        print("    sin contraseña, con nitr0s-alta")
    if r.returncode != 0:
        sys.exit(f"el alta falló en el servidor:\n{r.stderr.strip()}")
    try:
        doc = json.loads(r.stdout[r.stdout.index("{"):r.stdout.rindex("}") + 1])
    except (ValueError, json.JSONDecodeError):
        sys.exit(f"no entendí lo que devolvió el servidor:\n{r.stdout.strip()}")
    secreto = doc.get("secret_hex", "")
    if len(secreto) != 64:
        sys.exit("el secreto que dio el servidor no tiene 64 caracteres hexadecimales")
    print(f"    aparato {doc['device_id']} dado de alta, secreto de 32 bytes recibido")
    return secreto


def meter_identidad(c, device_id, secreto, ya_pidiendo=False):
    """Teclea la identidad nueva.

    Si el aparato ya está sin identidad no hay ventana que abrir ni opción que
    elegir: la pregunta sale sola en cada arranque.

    Devuelve False si, puesta la identidad, el aparato pide también el wifi o el servidor.
    """
    print("--- metiendo la identidad en el aparato ---")
    c.reiniciar()
    if ya_pidiendo:
        if not c.esperar("device_id (decimal)", 25):
            sys.exit("el aparato no pidió el device_id como se esperaba")
    else:
        if not c.esperar("pulsa cualquier tecla", 25):
            sys.exit("no salió la ventana de reconfigurar")
        c.decir("x", eco="x")
        if not c.esperar("Enter = nada", 10):
            sys.exit("no salió el menú de qué cambiar")
        c.decir("4", eco="4")
        if not c.esperar("device_id", 10):
            sys.exit("no pidió el device_id: ¿este firmware tiene la opción 4?")
    c.decir(str(device_id), eco=str(device_id))
    if not c.esperar("secreto (hexadecimal", 10):
        sys.exit("no pidió el secreto")
    # DE AQUÍ AL FINAL NO SE ENSEÑA NADA EN CRUDO. El tapado de arriba ya
    # protege, pero trocear por donde quiera el puerto serie podría partir el
    # secreto en dos lecturas y dejar fuera del patrón a cada mitad. Apagar el
    # eco justo antes de mandarlo no depende de eso.
    c.decir(secreto, eco="<64 caracteres hexadecimales, no se enseñan>")
    c.ver = False
    # La identidad ya está guardada. En un aparato recién grabado lo siguiente que
    # pregunta es el wifi, y eso lo escribe una persona.
    for _ in range(10):
        if c.esperar("Aprovisionado", 2):
            print("    el aparato dice: Aprovisionado. Reiniciando con la identidad nueva.")
            c.esperar(None, 15)
            return True
        if "SSID del wifi" in c.buf or "URL del servidor" in c.buf:
            return False
    print("    OJO: el aparato no dijo «Aprovisionado». Mira la consola a mano.")
    return True


def main():
    p = argparse.ArgumentParser(description="da de alta el aparato y le mete el secreto")
    p.add_argument("ssh", help="usuario@servidor, p. ej. usuario@192.168.1.50")
    p.add_argument("--puerto", default="/dev/cu.usbmodem101", help="puerto serie del aparato")
    p.add_argument("--url", default=None, help="URL que va en el provision.json del servidor")
    p.add_argument("--device-id", type=int, default=None,
                   help="para reanudar una ejecución que se cortó, o para un aparato "
                        "que todavía no tiene identidad")
    a = p.parse_args()

    url = a.url or "https://%s:9443" % a.ssh.split("@")[-1]

    c = Consola(a.puerto)
    try:
        device_id, pidiendo = device_id_del_arranque(c, a.device_id)
        print()
        print(f"    APUNTA ESTE NÚMERO: device_id {device_id}")
        print("    Si esto se corta a medias, hace falta para reanudar.")
        print()
        secreto = dar_de_alta(a.ssh, device_id, url)
        completo = meter_identidad(c, device_id, secreto, pidiendo)
    finally:
        secreto = None
        c.cerrar()

    print()
    if not completo:
        print("La identidad está puesta. Faltan el wifi y el servidor:")
        print("  herramientas/aparato.sh consola")
        print("Reinícialo, pulsa una tecla y Enter cuando lo ofrezca, y elige 3.")
        return
    print("Listo. El aparato se reinicia con la identidad nueva.")
    print("Para probarlo: pulsa a la vez las dos teclas laterales. Eso sincroniza y")
    print("calibra la pantalla.")


if __name__ == "__main__":
    main()
