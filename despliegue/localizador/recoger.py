#!/usr/bin/env python3
"""Pregunta a Apple dónde han oído al aparato y se lo cuenta a nitr0sd. Corre EN LA PI.

    recoger.py entrar   pide la cuenta de Apple y el código (lo llama localizador.sh)
    recoger.py mirar    pregunta y entrega lo que haya (lo llama cron, cada hora)

EXPERIMENTO, y no oficial: usa FindMy.py. Las posiciones llegan cifradas con la clave
pública que emite el aparato y se abren aquí, con la privada, que no sale de esta carpeta.
La cuenta tiene que ser una aparte: FindMy.py necesita guardar su contraseña para volver a
entrar cuando caduca la sesión, y queda en cuenta.json, que solo lee este usuario.
"""
import getpass
import json
import os
import subprocess
import sys
import time
from pathlib import Path

CASA = Path.home() / ".nitr0s-localizador"
CUENTA = CASA / "cuenta.json"
PARADO = CASA / "parado"
LIBRERIAS = CASA / "anisette.bin"
ENTREGA = ["sudo", "-n", "-u", "nitr0s", "/usr/local/sbin/nitr0s-posiciones"]


def clave():
    from cryptography.hazmat.primitives.serialization import load_pem_private_key
    from findmy import KeyPair

    k = load_pem_private_key((CASA / "clave.pem").read_bytes(), None)
    return KeyPair(k.private_numbers().private_value.to_bytes(28, "big"))


def guardar(cuenta):
    # Entera o nada: un corte a medias obligaría a volver a entrar.
    nuevo = CASA / "cuenta.nueva"
    cuenta.to_json(nuevo)
    nuevo.chmod(0o600)
    nuevo.replace(CUENTA)


def entregar(datos):
    r = subprocess.run(ENTREGA, input=json.dumps(datos), text=True, capture_output=True)
    if r.returncode:
        sys.exit("nitr0sd no lo ha cogido: " + r.stderr.strip())
    return r.stdout.strip()


def entrar():
    from findmy import AppleAccount, LocalAnisetteProvider, LoginState, SmsSecondFactorMethod

    clave()  # sin ella no hay nada que recoger: que se sepa antes de pedir la contraseña
    print("La cuenta de Apple APARTE, no la tuya. Lo que escribas se queda en esta Pi.")
    correo = input("  correo: ").strip()
    contrasena = getpass.getpass("  contraseña (no se ve al escribirla): ")
    print("entrando; la primera vez tarda un poco…")
    cuenta = AppleAccount(LocalAnisetteProvider(libs_path=LIBRERIAS))
    try:
        estado = cuenta.login(correo, contrasena)
        if estado == LoginState.REQUIRE_2FA:
            formas = cuenta.get_2fa_methods()
            if not formas:
                sys.exit("Apple pide un código y no dice cómo mandarlo")
            for i, f in enumerate(formas, 1):
                print("  %d. %s" % (i, "SMS al " + f.phone_number if isinstance(f, SmsSecondFactorMethod)
                                    else "En un dispositivo con esa cuenta"))
            n = input("  ¿por dónde mando el código? [1]: ").strip() or "1"
            if not n.isdigit() or not 1 <= int(n) <= len(formas):
                sys.exit("esa no está en la lista")
            forma = formas[int(n) - 1]
            forma.request()
            estado = forma.submit(input("  código: ").strip())
        if estado != LoginState.LOGGED_IN:
            sys.exit("Apple no ha dejado entrar (%s)" % estado.name)
        guardar(cuenta)
        PARADO.unlink(missing_ok=True)
    finally:
        cuenta.close()
    print("dentro")


def mirar():
    from findmy import AppleAccount, InvalidCredentialsError, UnauthorizedError

    if not CUENTA.exists():
        sys.exit("falta entrar: recoger.py entrar")
    # Insistir cada hora con una cuenta que Apple rechaza es la manera de que la bloquee.
    if PARADO.exists():
        sys.exit("parado: Apple rechazó la cuenta. Hay que volver a entrar")
    datos = {"mirado": int(time.time()), "error": "", "posiciones": []}
    try:
        k = clave()
        cuenta = AppleAccount.from_json(CUENTA, anisette_libs_path=LIBRERIAS)
        try:
            for r in cuenta.fetch_location_history(k):
                datos["posiciones"].append({
                    "t": int(r.timestamp.timestamp()), "lat": r.latitude, "lon": r.longitude,
                    "metros": r.horizontal_accuracy})
            guardar(cuenta)
        finally:
            cuenta.close()
    except (InvalidCredentialsError, UnauthorizedError) as e:
        PARADO.touch(mode=0o600)
        datos["error"] = "cuenta"
        print("Apple no acepta la cuenta:", type(e).__name__, file=sys.stderr)
    except Exception as e:  # lo que sea se cuenta en la consola, y se prueba en una hora
        datos["error"] = "apple"
        print("no ha salido:", type(e).__name__, file=sys.stderr)
    print(entregar(datos))
    return 1 if datos["error"] else 0


if __name__ == "__main__":
    os.umask(0o077)
    orden = {"entrar": entrar, "mirar": mirar}.get(sys.argv[1] if len(sys.argv) == 2 else "")
    if not orden:
        sys.exit(__doc__)
    sys.exit(orden())
