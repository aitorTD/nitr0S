#!/bin/sh
# Vigila los puertos serie y avisa en cuanto aparece o desaparece uno.
#
# Existe por un hecho observado en el primer día: el aparato enumeró a las
# 12:12 y a las 12:21 ya no estaba. Un ESP32 que se duerme apaga el USB y
# desaparece del Mac, así que el puerto es una VENTANA, no un estado.
#
# Y para abrir esa ventana hacen falta las dos manos —sujetar el aparato en la
# base pogo, mantener un botón, reiniciar—, que son justo las dos manos que no
# te quedan para estar ejecutando `ls` a ver si suena la flauta.
#
# No toca el aparato. Solo mira.
#
# Uso:  sh herramientas/esperar-puerto.sh [segundos]     (por defecto 120)

set -u
LIMITE="${1:-120}"

puertos() { ls /dev/cu.* 2>/dev/null | grep -v -i 'bluetooth\|debug-console' | sort; }

tipo_de() {
    case "$1" in
        *usbmodem*) echo "USB nativo (el chip habla USB él mismo: esptool y, con suerte, JTAG)" ;;
        *wchusbserial*) echo "puente CH340 (se flashea; sin JTAG)" ;;
        *usbserial*) echo "puente FTDI o CP210x (se flashea; sin JTAG)" ;;
        *) echo "desconocido" ;;
    esac
}

echo "Vigilando /dev/cu.* durante ${LIMITE}s. Ctrl+C para salir."
echo
echo "Mientras tanto, prueba a despertarlo y a entrar en modo descarga de ROM:"
echo "  · pulsa cualquier botón, por si solo estaba dormido;"
echo "  · o mantén un botón mientras lo asientas en la base, y prueba uno a"
echo "    uno y por parejas —en el ESP32-S3 el modo descarga es GPIO0 a tierra"
echo "    durante el reinicio, y todavía no sabemos qué botón lo baja."
echo

ANTES="$(puertos)"
if [ -n "$ANTES" ]; then
    echo "Ya hay puerto ahora mismo:"
    printf '%s\n' "$ANTES" | while read -r p; do echo "  $p — $(tipo_de "$p")"; done
    echo
fi

i=0
while [ "$i" -lt "$LIMITE" ]; do
    AHORA="$(puertos)"
    if [ "$AHORA" != "$ANTES" ]; then
        HORA="$(date +%H:%M:%S)"
        # Lo que hay ahora y no estaba:
        NUEVOS="$(printf '%s\n' "$AHORA" | while read -r p; do
            [ -n "$p" ] || continue
            printf '%s\n' "$ANTES" | grep -qxF "$p" || echo "$p"
        done)"
        # Lo que estaba y ya no:
        IDOS="$(printf '%s\n' "$ANTES" | while read -r p; do
            [ -n "$p" ] || continue
            printf '%s\n' "$AHORA" | grep -qxF "$p" || echo "$p"
        done)"
        [ -n "$NUEVOS" ] && printf '%s\n' "$NUEVOS" | while read -r p; do
            echo "[$HORA] APARECE  $p"
            echo "           $(tipo_de "$p")"
            echo "           Aprovecha AHORA, antes de que se duerma:"
            echo "             esptool --port $p chip-id"
            echo "             espefuse --port $p summary"
        done
        [ -n "$IDOS" ] && printf '%s\n' "$IDOS" | while read -r p; do
            echo "[$HORA] se va    $p"
            echo "           Se ha dormido o el contacto pogo se ha movido. Si"
            echo "           pasa siempre a los pocos segundos, méte el aparato"
            echo "           en modo descarga: ahí se queda quieto y despierto."
        done
        ANTES="$AHORA"
    fi
    sleep 1
    i=$((i + 1))
done

echo
echo "Se acabó el tiempo. Si no ha aparecido nada, repasa lo barato antes de"
echo "pensar en soldar: aparato despierto, CABLE DE DATOS (no de solo carga),"
echo "contactos limpios y alineados, y un puerto del Mac sin hub por medio."
