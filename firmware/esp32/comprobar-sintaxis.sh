#!/bin/sh
# Lee el firmware del aparato con un compilador, sin ESP-IDF y sin el aparato.
#
# No produce nada ejecutable: solo dice si los ficheros son C válido y si las
# llamadas cuadran con las firmas de ESP-IDF v6.1 que hay en
# cabeceras-de-mentira/. Es la red que faltaba entre «lo he escrito» y «lo
# grabo en el aparato», y es la ÚNICA comprobación posible mientras no haya un
# ESP-IDF a mano.
#
# Lo que esto NO dice: si las órdenes del panel son las correctas, si los
# tiempos cuadran, ni si el mapa de patas es el bueno. Eso solo lo dice el
# aparato.
set -eu
AQUI=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
# gnu11 y no c11: ESP-IDF compila con -std=gnu17, y su libc trae setenv,
# localtime_r, settimeofday y timegm, que en C estricto quedan escondidas. Con
# -std=c11 la comprobación daría errores que el aparato no tiene, y errores
# falsos son peores que ninguna comprobación: acaban con alguien apagándola.
FLAGS="-fsyntax-only -std=gnu11 -Wall -Wextra -Werror -I$AQUI/cabeceras-de-mentira"

echo "== el diagnóstico =="
# shellcheck disable=SC2086
"$CC" $FLAGS "$AQUI/diagnostico/main/diagnostico.c"
echo "  diagnostico.c"

echo "== el firmware de nitr0S =="
for f in nitr0s botones panel reloj bm8563 red sueno guardado ajustes consolapantalla selector energia tarjeta libroteca librospi epub tapa repasos_sd actualiza redes; do
    # shellcheck disable=SC2086
    "$CC" $FLAGS "$AQUI/nitr0s/main/$f.c"
    echo "  $f.c"
done

# SEGUNDA PASADA: el driver del panel con el mapa borrado.
#
# Antes esta pasada inyectaba patas inventadas para ABRIR el #if, porque sin
# mapa el driver entero quedaba dentro de un bloque que no compilaba nadie: el
# único código que toca el hardware era el único sin leer. Desde el 2026-12-16
# hay mapa (dossier F-34) y la pasada de arriba ya lo compila entero, así que
# ahora hace falta justo lo contrario: comprobar que la rama SIN mapa —la que
# se niega a escribir y devuelve PANEL_SIN_MAPA— sigue compilando. Es la que se
# usará el día que alguien porte esto a otra placa.
echo "== el driver del panel, con el mapa borrado =="
# shellcheck disable=SC2086
"$CC" $FLAGS \
    -DPATA_PANEL_SCK=-1 -DPATA_PANEL_MOSI=-1 -DPATA_PANEL_CS=-1 \
    -DPATA_PANEL_DC=-1 -DPATA_PANEL_RST=-1 -DPATA_PANEL_OCUPADO=-1 \
    "$AQUI/nitr0s/main/panel.c"
echo "  panel.c con el #if cerrado"

echo
echo "sin errores de sintaxis."
echo "Esto NO es compilarlo. Lo de verdad, con ESP-IDF cargado:"
echo "  cd $AQUI/nitr0s && idf.py set-target esp32s3 && idf.py build"
