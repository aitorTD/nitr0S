#!/bin/sh
# Lee el diagnóstico con un compilador, sin ESP-IDF y sin el aparato.
#
# No produce nada ejecutable: solo dice si el fichero es C válido y si las
# llamadas cuadran con las firmas de ESP-IDF v6.1. Es la red que faltaba entre
# «lo he escrito» y «lo grabo en el aparato».
set -eu
AQUI=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
echo "== leyendo diagnostico.c con $CC =="
"$CC" -fsyntax-only -std=c11 -Wall -Wextra -Werror \
    -I"$AQUI/cabeceras-de-mentira" \
    "$AQUI/diagnostico/main/diagnostico.c"
echo "sin errores de sintaxis."
echo
echo "Esto NO es compilarlo. Lo de verdad, con ESP-IDF cargado:"
echo "  cd $AQUI/diagnostico && idf.py build"
