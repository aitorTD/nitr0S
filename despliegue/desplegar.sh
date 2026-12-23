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

echo "== copiando =="
scp "/tmp/nitr0sd-$SUF" "$RAIZ/despliegue/nitr0sd.service" "$RAIZ/despliegue/instalar.sh" \
    "$RAIZ/despliegue/nitr0s-alta" "$RAIZ/despliegue/nitr0s-copia" \
    "$RAIZ/despliegue/nitr0s-firmware" "$RAIZ/despliegue/nitr0s-posiciones" "$DESTINO:~/"

echo "== instalando =="
ssh -t "$DESTINO" "chmod +x ~/instalar.sh && sudo VERSION_ESPERADA='$VERSION_COMPLETA' ~/instalar.sh ~/nitr0sd-$SUF"
