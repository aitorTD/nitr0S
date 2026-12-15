#!/bin/sh
# Caza la ventana de arranque: espera a que aparezca un puerto serie y, en el
# mismo instante, le pregunta quién es.
#
# Por qué existe. Observado en este aparato: a las 12:12 había
# /dev/cu.usbmodem1101 y ningún disco; a las 12:27, disco y ningún puerto. La
# explicación más probable es que al arrancar la ROM enumere su puerto
# serie-JTAG y, uno o dos segundos después, la aplicación de fábrica tome el
# USB y lo convierta en almacenamiento masivo.
#
# Si es eso, la ventana existe pero dura menos de lo que se tarda en teclear.
# Esto la caza: mira cinco veces por segundo y dispara solo.
#
# SOLO LECTURA. `chip-id` y `espefuse summary` leen. esptool reinicia el chip
# para hablar con él —eso no escribe en la flash— y de hecho es lo que puede
# dejarlo en modo descarga, que es justo lo que queremos.
#
# Uso:  sh herramientas/cazar-ventana.sh [segundos]     (por defecto 180)
#
# Con esto corriendo: desconecta el aparato de la base y vuelve a ponerlo, o
# reinícialo. Cada arranque es otra ventana.

set -u
LIMITE="${1:-180}"
SALIDA="informes-aparato"
mkdir -p "$SALIDA"
INF="$SALIDA/ventana-$(date +%Y-%m-%d-%H%M).txt"

ESPTOOL=""
for c in esptool esptool.py; do command -v "$c" >/dev/null 2>&1 && { ESPTOOL="$c"; break; }; done
ESPEFUSE=""
for c in espefuse espefuse.py; do command -v "$c" >/dev/null 2>&1 && { ESPEFUSE="$c"; break; }; done
[ -n "$ESPTOOL" ] || { echo "Falta esptool:  brew install esptool"; exit 1; }

puertos() { ls /dev/cu.* 2>/dev/null | grep -v -i 'bluetooth\|debug-console'; }

echo "Cazando la ventana durante ${LIMITE}s. Informe: $INF"
echo
echo "AHORA: quita el aparato de la base y vuelve a ponerlo, o reinícialo."
echo "Cada arranque abre otra ventana; esto dispara en cuanto vea el puerto."
echo

{
  echo "nitr0S — caza de la ventana de arranque"
  echo "fecha: $(date)"
} > "$INF"

i=0
while [ "$i" -lt "$((LIMITE * 5))" ]; do
    P="$(puertos | head -1)"
    if [ -n "$P" ]; then
        HORA="$(date +%H:%M:%S)"
        echo "[$HORA] ¡PUERTO! $P — preguntando sin perder un segundo"
        echo "" | tee -a "$INF"
        echo "[$HORA] puerto: $P" >> "$INF"

        echo "--- chip-id" | tee -a "$INF"
        "$ESPTOOL" --port "$P" chip-id 2>&1 | tee -a "$INF"

        echo "" | tee -a "$INF"
        echo "--- flash-id" | tee -a "$INF"
        "$ESPTOOL" --port "$P" flash-id 2>&1 | tee -a "$INF"

        if [ -n "$ESPEFUSE" ]; then
            echo "" | tee -a "$INF"
            echo "--- espefuse summary (EL SÍ O NO DEL PRIMER DÍA)" | tee -a "$INF"
            RES="$("$ESPEFUSE" --port "$P" summary 2>&1)"
            printf '%s\n' "$RES" | tee -a "$INF"
            echo "" | tee -a "$INF"
            # El mismo cuidado que en el guion del primer día: comprobar que
            # hay un resumen ANTES de interpretarlo. Un fallo y un resumen
            # limpio se parecen demasiado a un grep que solo busca lo malo.
            if ! printf '%s' "$RES" | grep -qiE 'MAC|WR_DIS|RD_DIS|SECURE_BOOT_EN'; then
                echo "*** NO SE HA LEÍDO NINGÚN eFUSE. Eso no es «están bien»," | tee -a "$INF"
                echo "    es «no se sabe». Vuelve a intentarlo." | tee -a "$INF"
            elif printf '%s' "$RES" | grep -qiE 'SECURE_BOOT_EN.*(True|\b1\b)'; then
                echo "*** SECURE_BOOT_EN QUEMADO: el firmware propio no puede" | tee -a "$INF"
                echo "    arrancar en esta unidad. Para aquí." | tee -a "$INF"
            else
                echo "No se ven los bits que matan el proyecto. Léelo entero igual." | tee -a "$INF"
            fi
        fi

        echo ""
        echo "Guardado en $INF"
        exit 0
    fi
    sleep 0.2
    i=$((i + 1))
done

echo
echo "No se ha abierto ninguna ventana en ${LIMITE}s."
echo
echo "Siguiente idea, por orden de pereza:"
echo "  1. Mira si el menú de ajustes de fábrica tiene algo tipo «modo USB»."
echo "     Muchos lectores dejan elegir entre disco y serie."
echo "  2. Modo descarga de ROM: GPIO0 a tierra durante el reinicio. Prueba"
echo "     cada botón y cada pareja mientras lo asientas en la base."
echo "  3. Si hay un agujerito de reinicio, un clip mientras mantienes botones."
echo "  4. Y solo entonces, abrir la carcasa a buscar la almohadilla de GPIO0."
