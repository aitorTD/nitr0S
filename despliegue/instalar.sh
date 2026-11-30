#!/bin/sh
# Instala nitr0sd en la Pi. Se ejecuta EN LA PI, con sudo.
#
#   sudo ./instalar.sh nitr0sd-arm64
#
# Es idempotente: se puede volver a ejecutar para actualizar el binario.
set -eu

BIN="${1:-nitr0sd-arm64}"
[ -f "$BIN" ] || { echo "no encuentro $BIN" >&2; exit 1; }

# Que el binario sea de la arquitectura de esta Pi, antes de instalarlo.
ARCO_PI="$(uname -m)"
ARCO_BIN="$(file -b "$BIN" | sed -n 's/.*ELF [0-9]*-bit LSB [^,]*, \([^,]*\).*/\1/p')"
echo "Pi: $ARCO_PI   binario: ${ARCO_BIN:-desconocido}"
case "$ARCO_PI:$ARCO_BIN" in
    aarch64:*ARM\ aarch64*) ;;
    armv*l:*ARM,*)          ;;
    *) echo "AVISO: la arquitectura del binario no parece la de esta Pi." >&2
       echo "       aarch64 necesita nitr0sd-arm64; armv7l necesita nitr0sd-armv7." >&2
       printf "¿seguir igualmente? [s/N] "; read -r r; [ "$r" = "s" ] || exit 1 ;;
esac

id -u nitr0s >/dev/null 2>&1 || useradd --system --home /var/lib/nitr0s --shell /usr/sbin/nologin nitr0s
install -d -o nitr0s -g nitr0s -m 0750 /var/lib/nitr0s
install -m 0755 "$BIN" /usr/local/bin/nitr0sd

# La página del aparato para el móvil, si vino en la copia.
if [ -f aparato.html ] && [ -f aparato.wasm ]; then
    install -d -o nitr0s -g nitr0s -m 0755 /var/lib/nitr0s/web
    install -m 0644 aparato.html aparato.wasm /var/lib/nitr0s/web/
    # El resto del armazón: el trabajador de servicio y los iconos, que son lo
    # que hace que se pueda instalar en la pantalla de inicio y abrir sin red.
    # Si faltan, el aparato sigue funcionando dentro del navegador, así que no
    # se aborta la instalación por ellos; se dice y punto.
    for f in sw.js manifiesto.json icono-192.png icono-512.png icono-apple.png \
             Inter.woff2 JetBrainsMono.woff2 GeistPixel.woff2 Geist.woff2 Michroma.woff2 SpaceGrotesk.woff2 SpaceMono.woff2 relieve.jpg; do
        if [ -f "$f" ]; then
            install -m 0644 "$f" /var/lib/nitr0s/web/
        else
            echo "AVISO: no llegó $f; el móvil funcionará, pero sin esto no se ve igual"
        fi
    done
    echo "aparato del móvil instalado en /var/lib/nitr0s/web"
fi
install -m 0644 nitr0sd.service /etc/systemd/system/nitr0sd.service

systemctl daemon-reload
systemctl enable nitr0sd
systemctl restart nitr0sd
sleep 1
systemctl --no-pager --lines=10 status nitr0sd || true

echo
echo "Comprobación:"
HELLO="$(curl -sS http://127.0.0.1:8080/hello || true)"
echo "$HELLO"

# Que lo que CORRE sea lo que se acaba de copiar. El servicio puede reiniciar
# con el binario de antes —un fichero en uso, un fallo al arrancar— y entonces
# el despliegue dice «hecho» sobre una versión que no es la nueva.
SIRVE="$(printf '%s' "$HELLO" | sed -n 's/.*"web_version":"\([^"]*\)".*/\1/p')"
if [ -n "${VERSION_ESPERADA:-}" ] && [ -n "$SIRVE" ] && [ "$SIRVE" != "$VERSION_ESPERADA" ]; then
    echo
    echo "AVISO: se desplegó la $VERSION_ESPERADA y el servicio sirve la $SIRVE."
    echo "       Mira el registro: journalctl -u nitr0sd -n 50"
fi

# Y que se LLEGUE desde fuera. El servicio escucha solo en loopback a
# propósito; quien lo expone es Funnel, y Funnel se apaga por su cuenta —un
# reinicio de la Pi, una sesión que caduca—. Cuando pasa, desde el móvil sale
# «no ha podido establecer una conexión segura» y el servidor está perfecto:
# el despliegue decía «hecho» y no había forma de llegar.
echo
if command -v tailscale >/dev/null 2>&1; then
    FUNNEL="$(tailscale funnel status 2>&1 || true)"
    case "$FUNNEL" in
        *"No serve config"*|*"no serve config"*|*"Funnel off"*|*"off"*)
            echo "AVISO: Funnel NO está sirviendo, así que desde fuera de la tailnet"
            echo "       no se llega. Se enciende con:"
            echo "         tailscale funnel --bg 8080"
            ;;
        *)
            echo "Funnel:"
            printf '%s\n' "$FUNNEL" | sed 's/^/  /'
            ;;
    esac
else
    echo "AVISO: no hay tailscale en esta Pi; desde fuera no se llega."
fi
echo
echo "Siguiente: crear el usuario de la consola y dar de alta el aparato."
echo "  sudo -u nitr0s /usr/local/bin/nitr0sd -db /var/lib/nitr0s/nitr0s.db -add-user aitor"
echo "  sudo -u nitr0s /usr/local/bin/nitr0sd -db /var/lib/nitr0s/nitr0s.db \\"
echo "       -provision 1 -provision-out /var/lib/nitr0s -provision-url https://<tu-nombre>.ts.net"
