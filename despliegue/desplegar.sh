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

# La versión del sistema. Sale del fichero VERSION y del commit que se está
# desplegando, y NO es un adorno: donde el aparato la enseña, lo que pone es
# exactamente lo que está corriendo. Un número escrito a mano en una pantalla
# envejece sin que nadie se entere, y entonces deja de servir para lo único
# que sirve una versión, que es saber qué tienes delante cuando algo falla.
#
# Si el árbol tiene cambios sin commitear, lo dice: lo que se sube no está en
# ningún sitio más que en tu portátil.
VERSION="$(cat "$RAIZ/VERSION")"
COMMIT="$(git -C "$RAIZ" rev-parse --short HEAD 2>/dev/null || echo desconocido)"
git -C "$RAIZ" diff --quiet 2>/dev/null && git -C "$RAIZ" diff --cached --quiet 2>/dev/null \
    || COMMIT="$COMMIT-sucio"
VERSION_COMPLETA="$VERSION+$COMMIT"
echo "== versión: $VERSION_COMPLETA =="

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
    go build -trimpath -ldflags="-s -w -X main.version=$VERSION_COMPLETA" \
        -o "/tmp/nitr0sd-$SUF" ./cmd/nitr0sd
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
WEB="$WEB Inter.woff2 JetBrainsMono.woff2 GeistPixel.woff2 Geist.woff2 Michroma.woff2 SpaceGrotesk.woff2 SpaceMono.woff2 relieve.jpg"
RUTAS_WEB=""
for f in $WEB; do
    [ -f "$RAIZ/firmware/wasm/$f" ] || { echo "falta firmware/wasm/$f" >&2; exit 1; }
    RUTAS_WEB="$RUTAS_WEB $RAIZ/firmware/wasm/$f"
done

# La versión se estampa en una COPIA de la página, nunca en el fichero del
# repositorio: si se escribiera ahí, cada despliegue dejaría el árbol sucio y
# el propio marcador de «sucio» se volvería mentira.
ESTAMPADA="/tmp/nitr0s-aparato-$SUF.html"
sed "s|^const VERSION = '[^']*';|const VERSION = '$VERSION_COMPLETA';|" \
    "$RAIZ/firmware/wasm/aparato.html" > "$ESTAMPADA"
grep -q "const VERSION = '$VERSION_COMPLETA';" "$ESTAMPADA" || {
    echo "no se pudo estampar la versión en aparato.html" >&2; exit 1; }
RUTAS_WEB="$(printf '%s' "$RUTAS_WEB" | sed "s|$RAIZ/firmware/wasm/aparato.html|$ESTAMPADA|")"

echo "== copiando =="
scp "/tmp/nitr0sd-$SUF" "$RAIZ/despliegue/nitr0sd.service" "$RAIZ/despliegue/instalar.sh" \
    "$RAIZ/despliegue/nitr0s-alta" "$RAIZ/despliegue/nitr0s-copia" \
    "$RAIZ/despliegue/nitr0s-firmware" "$DESTINO:~/"
# shellcheck disable=SC2086
scp $RUTAS_WEB "$DESTINO:~/"
# scp deja la copia con su propio nombre; en la Pi tiene que llamarse como
# siempre, que es lo que busca instalar.sh.
ssh "$DESTINO" "mv ~/$(basename "$ESTAMPADA") ~/aparato.html"

echo "== instalando =="
ssh -t "$DESTINO" "chmod +x ~/instalar.sh && sudo VERSION_ESPERADA='$VERSION_COMPLETA' ~/instalar.sh ~/nitr0sd-$SUF"
