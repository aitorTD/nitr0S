#!/bin/sh
# Prueba de extremo a extremo: consola -> servidor -> aparato.
#
# Levanta un servidor de verdad, da de alta un aparato, escribe ítems DESDE LA
# CONSOLA WEB como lo haría una persona, y hace que el simulador los baje y los
# fusione, con el sobre firmado y el antirreplay de por medio.
#
# Es la parte de sincronización de la Puerta 1: las dos implementaciones
# hablando por HTTP, sin ningún atajo.
set -eu

RAIZ="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d)"
PUERTO="${PUERTO:-8099}"
CLAVE="contrasena-de-prueba"
trap 'kill ${PID:-0} 2>/dev/null || true; rm -rf "$TMP"' EXIT
# no_proxy en el entorno en vez de --noproxy '*' en una variable: dentro de una
# variable sin comillas, el asterisco lo expandiría el shell.
no_proxy='*'
export no_proxy
CURL="curl -sf"

echo "== compilando el servidor =="
cd "$RAIZ/servidor" && GOTOOLCHAIN=local go build -o "$TMP/nitr0sd" ./cmd/nitr0sd

echo "== dando de alta el aparato 208 y el usuario de la consola =="
"$TMP/nitr0sd" -db "$TMP/n.db" -provision 208 -provision-out "$TMP" \
    -provision-url "http://127.0.0.1:$PUERTO" >/dev/null
printf '%s\n' "$CLAVE" | "$TMP/nitr0sd" -db "$TMP/n.db" -add-user aitor >/dev/null

echo "== arrancando el servidor =="
"$TMP/nitr0sd" -db "$TMP/n.db" -listen "127.0.0.1:$PUERTO" -device-id 208 >"$TMP/srv.log" 2>&1 &
PID=$!
i=0
while [ $i -lt 40 ]; do
    $CURL -o /dev/null "http://127.0.0.1:$PUERTO/hello" 2>/dev/null && break
    i=$((i+1))
done
$CURL -o /dev/null "http://127.0.0.1:$PUERTO/hello" || { echo "el servidor no arrancó"; cat "$TMP/srv.log"; exit 1; }

echo "== la consola escribe tres ítems, como una persona =="
$CURL -c "$TMP/ck" -b "$TMP/ck" -o /dev/null \
    -d "usuario=aitor&clave=$CLAVE" "http://127.0.0.1:$PUERTO/login"
for t in "Leche entera" "Pan de centeno" "Pilas AAA"; do
    $CURL -c "$TMP/ck" -b "$TMP/ck" -o /dev/null \
        --data-urlencode "texto=$t" "http://127.0.0.1:$PUERTO/listas/crear"
done
echo "   escritos desde la consola: Leche entera, Pan de centeno, Pilas AAA"

echo "== y cambia el tema, quita Pomodoro y pone Tarjetas =="
$CURL -b "$TMP/ck" -o /dev/null -d "tema=6" "http://127.0.0.1:$PUERTO/temas"
$CURL -b "$TMP/ck" -o /dev/null -d "id=pomodoro&hecho=0" "http://127.0.0.1:$PUERTO/apps/poner"
$CURL -b "$TMP/ck" -o /dev/null -d "id=tarjetas&hecho=1" "http://127.0.0.1:$PUERTO/apps/poner"

echo "== el aparato sincroniza (ciclos sueltos) =="
cd "$RAIZ/firmware"
./nitr0sim . -sinc "$TMP/provision.json" 127.0.0.1 "$PUERTO"

echo
echo "== y el recorrido COMPLETO: apps, árbitro y sincronización en una ejecución =="
mkdir -p "$TMP/fotogramas"
./nitr0sim "$TMP/fotogramas" -completo "$TMP/provision.json" 127.0.0.1 "$PUERTO" >"$TMP/completo.txt" ||
    { cat "$TMP/completo.txt"; exit 1; }
cat "$TMP/completo.txt"
AJUSTES="$(grep "tema: " "$TMP/completo.txt")"
case "$AJUSTES" in
    *pomodoro*) echo "FALLO: el aparato no ha quitado Pomodoro"; exit 1 ;;
    *"tema: Outer Wilds"*notas*tarjetas* | *"tema: Outer Wilds"*tarjetas*notas*) echo "   el aparato lleva el tema y las apps de la consola" ;;
    *) echo "FALLO: el tema o las apps no llegaron al aparato"; exit 1 ;;
esac

echo
echo "== y la consola ve lo que escribió el aparato =="
# La otra dirección: lo que el aparato subió tiene que aparecer en la web.
PAG="$($CURL -c "$TMP/ck" -b "$TMP/ck" "http://127.0.0.1:$PUERTO/listas")"
FALTA=0
for t in "Pilas de" "Caf" "Pan de centeno" "Pegamento"; do
    if printf '%s' "$PAG" | grep -q "$t"; then
        echo "   la consola muestra: $t..."
    else
        echo "   FALTA en la consola: $t"
        FALTA=1
    fi
done
[ "$FALTA" = 0 ] || { echo "FALLO: la subida del aparato no llegó a la consola"; exit 1; }

$CURL -b "$TMP/ck" "http://127.0.0.1:$PUERTO/listas?ver=hechos" | grep -q "Leche entera" ||
    { echo "FALLO: lo marcado en el aparato no llegó a la consola"; exit 1; }
echo "   la consola muestra lo que se marcó en el aparato"
$CURL -c "$TMP/ck" -b "$TMP/ck" "http://127.0.0.1:$PUERTO/resultados" | grep -q "2 respuestas · 50% de aciertos" ||
    { echo "FALLO: las respuestas de los tests no llegaron a la consola"; exit 1; }
echo "   la consola muestra las respuestas de los tests"

$CURL -b "$TMP/ck" "http://127.0.0.1:$PUERTO/apps" | grep -q "Quitar Notas" ||
    { echo "FALLO: la consola no sabe que el aparato tiene Notas"; exit 1; }
echo "   la consola sabe qué apps tenía puestas el aparato"

$CURL -b "$TMP/ck" "http://127.0.0.1:$PUERTO/estadisticas?ver=anyo" > "$TMP/est"
for t in "<b>13 min</b>" "<b>312</b>" "Los pazos de Ulloa" '<b class="cuanto">3</b>'; do
    grep -qF "$t" "$TMP/est" || { echo "FALLO: las estadísticas de la consola no dicen: $t"; exit 1; }
done
echo "   la consola cuenta lo leído en el aparato"

echo
echo "camino completo correcto: consola -> servidor -> aparato -> servidor -> consola"
