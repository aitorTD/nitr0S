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
# --- El certificado de la red de casa ----------------------------------------
#
# El aparato no puede entrar en el tailnet, así que para él Tailscale no existe
# y hacía falta una puerta en la red local. Esa puerta va con TLS, y el
# certificado tiene que ser PROPIO: una CA pública no firma —ni debe firmar— un
# certificado para 192.168.0.36.
#
# Se genera aquí, en la Pi, UNA SOLA VEZ. La clave privada no sale de este
# disco nunca; lo que viaja al firmware es solo ca.crt, que es público por
# definición. Y si ya existe no se toca, porque regenerarla dejaría al aparato
# —que lleva la vieja clavada dentro— sin poder hablar hasta un reflasheo.
#
# P-256 y no Ed25519 porque quien tiene que verificar esto es mbedTLS dentro de
# un ESP32, y ahí Ed25519 en X.509 no existe.
TLSDIR=/var/lib/nitr0s/tls
if [ -f "$TLSDIR/ca.crt" ] && [ -f "$TLSDIR/servidor.crt" ]; then
    echo "certificado propio: ya estaba, no se toca"
    echo "  caduca: $(openssl x509 -in "$TLSDIR/servidor.crt" -noout -enddate | cut -d= -f2)"
else
    echo "certificado propio: no había, lo genero"
    install -d -o nitr0s -g nitr0s -m 0750 "$TLSDIR"

    # Las direcciones de esta Pi, tal y como las tiene ahora mismo. Van al
    # certificado como IP y TAMBIÉN como nombre: mbedTLS compara el host de la
    # URL con los nombres del certificado como texto, y el host de una URL con
    # IP es el texto «192.168.0.36». Poner una IP de nombre es impropio contra
    # una CA pública; contra la nuestra es lo que hace que funcione.
    SANS="DNS:$(hostname),DNS:$(hostname).local,DNS:localhost,IP:127.0.0.1"
    for ip in $(ip -4 -br addr show scope global 2>/dev/null | awk '{print $3}' | cut -d/ -f1); do
        SANS="$SANS,IP:$ip,DNS:$ip"
    done
    echo "  nombres del certificado: $SANS"

    openssl ecparam -name prime256v1 -genkey -noout -out "$TLSDIR/ca.key"
    openssl req -x509 -new -key "$TLSDIR/ca.key" -sha256 -days 3650         -subj "/CN=nitr0S CA de casa" -out "$TLSDIR/ca.crt"

    openssl ecparam -name prime256v1 -genkey -noout -out "$TLSDIR/servidor.key"
    openssl req -new -key "$TLSDIR/servidor.key"         -subj "/CN=nitr0S servidor" -out "$TLSDIR/servidor.csr"

    EXT="$(mktemp)"
    cat > "$EXT" <<EXTFIN
basicConstraints = critical,CA:FALSE
keyUsage = critical,digitalSignature,keyEncipherment
extendedKeyUsage = serverAuth
subjectAltName = $SANS
EXTFIN
    openssl x509 -req -in "$TLSDIR/servidor.csr" -CA "$TLSDIR/ca.crt"         -CAkey "$TLSDIR/ca.key" -CAcreateserial -sha256 -days 3650         -extfile "$EXT" -out "$TLSDIR/servidor.crt"
    rm -f "$EXT" "$TLSDIR/servidor.csr"

    chown nitr0s:nitr0s "$TLSDIR"/*
    chmod 0600 "$TLSDIR/ca.key" "$TLSDIR/servidor.key"
    chmod 0644 "$TLSDIR/ca.crt" "$TLSDIR/servidor.crt"
    echo "  generado. El firmware necesita $TLSDIR/ca.crt clavado dentro."
fi

# Y una copia del certificado de la CA donde se pueda LEER sin ser root.
#
# $TLSDIR vive dentro de /var/lib/nitr0s, que es 0750 del usuario nitr0s para
# que nadie más toque la base de datos. Eso está bien para la clave privada y
# fatal para el certificado: hay que poder traérselo con scp para empotrarlo en
# el firmware, y pedir sudo para copiar un fichero público es pedirlo para
# nada.
#
# Se copia en cada instalación, no solo al generarlo, para que una CA
# regenerada a mano no deje aquí la de antes.
install -d -m 0755 /etc/nitr0s
install -m 0644 "$TLSDIR/ca.crt" /etc/nitr0s/ca.crt
echo "certificado de la CA, legible, en /etc/nitr0s/ca.crt"
echo "  para el firmware:  scp $(whoami)@$(hostname -I 2>/dev/null | awk '{print $1}'):/etc/nitr0s/ca.crt firmware/esp32/nitr0s/main/ca-de-casa.pem"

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
