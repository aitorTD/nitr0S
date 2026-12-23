#!/bin/sh
# Pone en la Pi la parte del localizador que recoge las posiciones. Se ejecuta EN EL MAC.
#
#   ./localizador.sh usuario@pi            lo instala, pide la cuenta y mira cada hora
#   ./localizador.sh --quitar usuario@pi   deja de mirar y olvida la cuenta
#
# Va después de ./desplegar.sh. La cuenta de Apple tiene que ser una APARTE y se escribe en
# la Pi, por esta misma ventana: aquí no se queda. La clave del aparato ya está allí (la
# creó herramientas/localizador.py) y no se toca.
set -eu

QUITAR=
[ "${1:-}" != --quitar ] || { QUITAR=1; shift; }
PI="${1:-}"
case "$PI" in ""|-*|*[!A-Za-z0-9@._-]*) echo "uso: ./localizador.sh [--quitar] usuario@pi" >&2; exit 2 ;; esac
AQUI="$(cd "$(dirname "$0")" && pwd)"

if [ -n "$QUITAR" ]; then
    ssh "$PI" 'crontab -l 2>/dev/null | grep -v nitr0s-localizador | crontab -
               rm -f ~/.nitr0s-localizador/cuenta.json ~/.nitr0s-localizador/parado
               echo "ya no se mira, y la cuenta está olvidada. La clave del aparato sigue."'
    exit 0
fi

ssh "$PI" 'set -eu
    [ -s ~/.nitr0s-localizador/clave.pem ] || { echo "la Pi no tiene la clave del aparato: herramientas/localizador.py" >&2; exit 1; }
    [ -x /usr/local/sbin/nitr0s-posiciones ] || { echo "el servidor es de antes: primero ./desplegar.sh" >&2; exit 1; }
    [ "$(uname -m)" = aarch64 ] || { echo "hace falta un sistema de 64 bits en la Pi" >&2; exit 1; }
    python3 -c "import sys, venv, ensurepip; sys.exit(sys.version_info < (3, 10))" 2>/dev/null || {
        echo "en la Pi falta algo de Python: sudo apt install python3-venv" >&2; exit 1; }'
scp -q "$AQUI/localizador/recoger.py" "$AQUI/localizador/requisitos.txt" "$PI:.nitr0s-localizador/"

echo "== instalando en la Pi (un par de minutos la primera vez) =="
ssh "$PI" 'set -eu
    cd ~/.nitr0s-localizador
    [ -x venv/bin/python ] || python3 -m venv venv
    venv/bin/pip install -q --disable-pip-version-check --only-binary=:all: -r requisitos.txt'

echo "== la cuenta de Apple =="
ssh -t "$PI" '~/.nitr0s-localizador/venv/bin/python ~/.nitr0s-localizador/recoger.py entrar'

echo "== mirando =="
# Programado solo si la primera sale. El minuto es el que sea menos en punto.
ssh "$PI" 'set -eu
    cd ~/.nitr0s-localizador
    venv/bin/python recoger.py mirar
    { crontab -l 2>/dev/null | grep -v nitr0s-localizador || true
      echo "23 * * * * $HOME/.nitr0s-localizador/venv/bin/python $HOME/.nitr0s-localizador/recoger.py mirar >$HOME/.nitr0s-localizador/ultimo.log 2>&1"
    } | crontab -'
echo "programado: una vez por hora. Se ve en la consola, en Localizador."
