#!/bin/sh
# El móvil de verdad: servido desde la Pi, con credenciales propias, bajando lo
# que escribió la consola y subiendo lo que se marca con el dedo.
set -eu
RAIZ="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d)"
PUERTO="${PUERTO:-8089}"
CLAVE="contrasena-de-prueba"
no_proxy='*'; export no_proxy
CURL="curl -sf"
trap 'kill ${PID:-0} 2>/dev/null || true; rm -rf "$TMP"' EXIT

echo "== compilando servidor y wasm =="
cd "$RAIZ/servidor" && GOTOOLCHAIN=local go build -o "$TMP/nitr0sd" ./cmd/nitr0sd
cd "$RAIZ/firmware" && make wasm >/dev/null

echo "== preparando =="
printf '%s\n' "$CLAVE" | "$TMP/nitr0sd" -db "$TMP/n.db" -add-user aitor >/dev/null
"$TMP/nitr0sd" -db "$TMP/n.db" -listen "127.0.0.1:$PUERTO" -device-id 1 \
    -web-dir "$RAIZ/firmware/wasm" >"$TMP/srv.log" 2>&1 &
PID=$!
i=0; while [ $i -lt 40 ]; do $CURL -o /dev/null "http://127.0.0.1:$PUERTO/hello" 2>/dev/null && break; i=$((i+1)); done
$CURL -o /dev/null "http://127.0.0.1:$PUERTO/hello" || { echo "no arrancó"; cat "$TMP/srv.log"; exit 1; }

echo "== la consola escribe tres ítems =="
$CURL -c "$TMP/ck" -b "$TMP/ck" -o /dev/null -d "usuario=aitor&clave=$CLAVE" "http://127.0.0.1:$PUERTO/login"
for t in "Leche entera" "Pan de centeno" "Pilas AAA"; do
    $CURL -c "$TMP/ck" -b "$TMP/ck" -o /dev/null --data-urlencode "texto=$t" \
        "http://127.0.0.1:$PUERTO/listas/crear"
done

echo "== y dos recordatorios, uno con hora y otro sin =="
# La hora va como datetime-local; el servidor la convierte a segundos Unix.
MANANA=$(date -d "tomorrow 09:00" +%Y-%m-%dT%H:%M 2>/dev/null || date -v+1d +%Y-%m-%dT09:00)
$CURL -c "$TMP/ck" -b "$TMP/ck" -o /dev/null \
    --data-urlencode "texto=Llamar al medico" --data-urlencode "cuando=$MANANA" \
    "http://127.0.0.1:$PUERTO/recordatorios/crear"
$CURL -c "$TMP/ck" -b "$TMP/ck" -o /dev/null \
    --data-urlencode "texto=Comprar el regalo" \
    "http://127.0.0.1:$PUERTO/recordatorios/crear"

echo "== el móvil =="
PUERTO=$PUERTO CLAVE=$CLAVE node "$RAIZ/firmware/pruebas/movil.js"
