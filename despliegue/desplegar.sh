#!/bin/sh
# Compila y despliega nitr0sd en la Pi. Se ejecuta EN TU ORDENADOR.
#
#   ./desplegar.sh pi@nitr0s.local
#
# Detecta la arquitectura de la Pi por SSH y compila la que toca, así que
# resuelve Q12 por el camino en vez de preguntarla.
set -eu

DESTINO="${1:?uso: ./desplegar.sh usuario@host}"
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"

echo "== arquitectura de la Pi =="
ARCO="$(ssh "$DESTINO" 'uname -m')"
case "$ARCO" in
    aarch64) GOARCH=arm64; GOARM=;   SUF=arm64 ;;
    armv7l)  GOARCH=arm;   GOARM=7;  SUF=armv7 ;;
    armv6l)  GOARCH=arm;   GOARM=6;  SUF=armv6 ;;
    *) echo "arquitectura no contemplada: $ARCO" >&2; exit 1 ;;
esac
echo "$ARCO -> GOARCH=$GOARCH${GOARM:+ GOARM=$GOARM}"

echo "== compilando =="
cd "$RAIZ/servidor"
CGO_ENABLED=0 GOOS=linux GOARCH="$GOARCH" GOARM="${GOARM:-}" \
    go build -trimpath -ldflags="-s -w" -o "/tmp/nitr0sd-$SUF" ./cmd/nitr0sd
ls -lh "/tmp/nitr0sd-$SUF" | awk '{print $5, $NF}'

echo "== el aparato para el móvil =="
# Se intenta recompilar, pero NO se da por fallado el despliegue si no se
# puede: el .wasm está versionado precisamente para esto. El clang de Apple,
# por ejemplo, no trae el objetivo wasm32, así que en un Mac esto no compila y
# no pasa nada.
if (cd "$RAIZ/firmware" && make wasm) >/dev/null 2>&1; then
    echo "  wasm recompilado"
else
    echo "  no se pudo recompilar aquí; se usa el del repositorio"
fi
[ -f "$RAIZ/firmware/wasm/aparato.wasm" ] || { echo "falta firmware/wasm/aparato.wasm" >&2; exit 1; }

# Todo lo que sirve /aparato/. Se listan uno a uno y se comprueba que estén:
# un glob silencioso dejaría el móvil sin icono o sin el trabajador de
# servicio y el fallo solo se vería al instalarlo en la pantalla de inicio.
WEB="aparato.html aparato.wasm sw.js manifiesto.json icono-192.png icono-512.png icono-apple.png"
# Las tipografías y el relieve del fondo. Van aquí y no en un glob por la
# misma razón que el resto: si falta una, el móvil se abre con la letra del
# sistema y PARECE que el despliegue no ha aplicado el estilo.
WEB="$WEB Inter.woff2 JetBrainsMono.woff2 PixelifySans.woff2 Michroma.woff2 SpaceGrotesk.woff2 SpaceMono.woff2 relieve.jpg"
RUTAS_WEB=""
for f in $WEB; do
    [ -f "$RAIZ/firmware/wasm/$f" ] || { echo "falta firmware/wasm/$f" >&2; exit 1; }
    RUTAS_WEB="$RUTAS_WEB $RAIZ/firmware/wasm/$f"
done

echo "== copiando =="
scp "/tmp/nitr0sd-$SUF" "$RAIZ/despliegue/nitr0sd.service" "$RAIZ/despliegue/instalar.sh" "$DESTINO:~/"
# shellcheck disable=SC2086
scp $RUTAS_WEB "$DESTINO:~/"

echo "== instalando =="
ssh -t "$DESTINO" "chmod +x ~/instalar.sh && sudo ~/instalar.sh ~/nitr0sd-$SUF"
