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
for f in nitr0s botones panel reloj red sueno guardado ajustes consolapantalla selector; do
    # shellcheck disable=SC2086
    "$CC" $FLAGS "$AQUI/nitr0s/main/$f.c"
    echo "  $f.c"
done

# SEGUNDA PASADA: el driver del panel con unas patas de mentira.
#
# Sin esto, la comprobación de arriba lee panel.c con PANEL_MAPEADO a falso y
# todo el driver de verdad queda dentro de un #if que no compila nadie. O sea:
# el único código que toca el hardware sería el único sin leer. Las patas que
# se inyectan NO son una propuesta —son números cualesquiera de la lista de
# candidatas— y no llegan a ninguna imagen: solo abren el #if.
echo "== el driver del panel, con patas de mentira =="
# shellcheck disable=SC2086
"$CC" $FLAGS \
    -DPATA_PANEL_SCK=12 -DPATA_PANEL_MOSI=11 -DPATA_PANEL_CS=13 \
    -DPATA_PANEL_DC=17 -DPATA_PANEL_RST=18 -DPATA_PANEL_OCUPADO=21 \
    "$AQUI/nitr0s/main/panel.c"
echo "  panel.c con el #if abierto"

echo
echo "sin errores de sintaxis."
echo "Esto NO es compilarlo. Lo de verdad, con ESP-IDF cargado:"
echo "  cd $AQUI/nitr0s && idf.py set-target esp32s3 && idf.py build"
