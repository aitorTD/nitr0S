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

# La app del móvil se quitó el 23-12-2026, y las letras de la consola van dentro del
# binario. Lo que dejaron las instalaciones de antes se borra por su nombre, y la carpeta
# solo si se queda vacía.
WEB=/var/lib/nitr0s/web
if [ -d "$WEB" ]; then
    for f in aparato.html aparato.wasm sw.js manifiesto.json icono-192.png icono-512.png icono-apple.png \
             Inter.woff2 JetBrainsMono.woff2 GeistPixel.woff2 Geist.woff2 Michroma.woff2 SpaceGrotesk.woff2 \
             SpaceMono.woff2 relieve.jpg; do
        rm -f "$WEB/$f"
    done
    rmdir "$WEB" 2>/dev/null || echo "queda algo en $WEB que no es nuestro; no se toca"
fi

# --- El certificado de la red de casa ----------------------------------------
#
# El aparato no puede entrar en el tailnet, así que para él Tailscale no existe
# y hacía falta una puerta en la red local. Esa puerta va con TLS, y el
# certificado tiene que ser PROPIO: una CA pública no firma —ni debe firmar— un
# certificado para 192.168.1.50.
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
    # IP es el texto «192.168.1.50». Poner una IP de nombre es impropio contra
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

# La clave de la CA solo hace falta para firmar, y eso lo hace este guion como root. El servicio no
# la necesita, así que no la puede leer: con ella, quien se colara en él podría hacerse pasar por
# la Pi ante el aparato para siempre.
[ ! -f "$TLSDIR/ca.key" ] || { chown root:root "$TLSDIR/ca.key" && chmod 0600 "$TLSDIR/ca.key"; }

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

# --- El alta de aparatos sin contraseña --------------------------------------
#
# El alta tiene que correr como `nitr0s`, porque la base de datos es suya, y eso
# obligaba a teclear la contraseña de sudo cada vez que un aparato y el servidor
# dejaban de reconocerse. Pedido por el autor el 19-12-2026: «quita el sudo».
#
# Lo que se abre NO es la base de datos. Ahí dentro están los secretos de todos
# los aparatos y el alta solo necesita escribir uno, así que dar permiso de
# lectura sobre el fichero sería pagar de más por algo que no se necesita. Lo
# que se abre es UN COMANDO, nitr0s-alta, que acepta un argumento y comprueba
# que son dígitos.
#
# Por eso la regla no lleva comodines, y es importante que no los lleve: un
# comodín sobre `nitr0sd` habría dejado pasar cualquier otra bandera —otro -db,
# otro -provision-out, levantar un servidor— y eso no es un permiso acotado,
# es el usuario `nitr0s` entero. Aquí quien valida los argumentos es el guion.
#
# LO QUE ESTO CONCEDE, dicho sin adornos: quien pueda entrar por ssh como este
# usuario podrá dar de alta un aparato sin saber la contraseña. No podrá leer
# los secretos que ya hay, ni borrarlos, ni tocar nada más. Si eso no se quiere,
# se borra /etc/sudoers.d/nitr0s-alta y todo vuelve a pedir contraseña; el guion
# de aprovisionar lo intenta sin contraseña y, si no puede, la pide.
install -m 0755 nitr0s-alta /usr/local/sbin/nitr0s-alta
# Y la segunda, por el mismo camino: la copia de seguridad, que sale sin secretos y no
# acepta argumentos. Quien tenga este permiso puede leer las listas, los bancos y las
# respuestas, que es lo mismo que enseña la consola.
install -m 0755 nitr0s-copia /usr/local/sbin/nitr0s-copia
# Y la tercera: publicar una versión del aparato, que lee de la entrada estándar. Quien
# tenga este permiso decide qué firmware se le ofrece al aparato; se lo pone él, a mano,
# desde Ajustes.
install -m 0755 nitr0s-firmware /usr/local/sbin/nitr0s-firmware

QUIEN="${SUDO_USER:-}"

# El localizador se quitó el 23-12-2026: sin una cuenta de Apple aparte no había a quién
# preguntarle. Lo que dejó se borra por su nombre, y su carpeta solo si se queda vacía.
rm -f /usr/local/sbin/nitr0s-posiciones /etc/sudoers.d/nitr0s-posiciones
CASA="$([ -z "$QUIEN" ] || getent passwd "$QUIEN" | cut -d: -f6)"
if [ -n "$CASA" ] && [ -d "$CASA/.nitr0s-localizador" ]; then
    rm -f "$CASA/nitr0s-posiciones" "$CASA/.nitr0s-localizador/clave.pem"
    rmdir "$CASA/.nitr0s-localizador" 2>/dev/null && echo "localizador: borrada su clave" ||
        echo "localizador: borrada su clave; queda algo más en $CASA/.nitr0s-localizador"
fi
if [ -n "$QUIEN" ] && [ "$QUIEN" != "root" ]; then
    # visudo -cf comprueba la sintaxis ANTES de dejar el fichero en su sitio: un
    # sudoers con una errata deja la máquina sin sudo, y esta máquina está al
    # otro lado de la casa.
    #
    # Las comillas vacías del final son de sudoers: sin argumentos, ninguno.
    for orden in 'nitr0s-alta' 'nitr0s-copia ""' 'nitr0s-firmware ""'; do
        nombre="${orden%% *}"
        REGLA="$(mktemp)"
        printf '%s ALL=(nitr0s) NOPASSWD: /usr/local/sbin/%s\n' "$QUIEN" "$orden" > "$REGLA"
        if visudo -cf "$REGLA" >/dev/null 2>&1; then
            install -m 0440 "$REGLA" "/etc/sudoers.d/$nombre"
            echo "«$QUIEN» puede usar $nombre sin contraseña"
        else
            echo "OJO: la regla de sudoers de $nombre no pasa visudo; no la instalo" >&2
        fi
        rm -f "${REGLA:?}"
    done
else
    echo "sin SUDO_USER: no instalo las reglas de sudoers"
fi

install -m 0644 nitr0sd.service /etc/systemd/system/nitr0sd.service

systemctl daemon-reload
systemctl enable nitr0sd
systemctl restart nitr0sd
sleep 1
systemctl --no-pager --lines=10 status nitr0sd || true

echo
echo "Comprobación:"
HELLO="$(curl -sS --retry 10 --retry-delay 1 --retry-connrefused http://127.0.0.1:8080/hello || true)"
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
# reinicio de la Pi, una sesión que caduca—. Cuando pasa, desde fuera sale
# «no ha podido establecer una conexión segura» y el servidor está perfecto:
# el despliegue decía «hecho» y no había forma de llegar.
echo
if command -v tailscale >/dev/null 2>&1; then
    FUNNEL="$(tailscale funnel status 2>&1 || true)"
    case "$FUNNEL" in
        *"No serve config"*|*"no serve config"*|*"Funnel off"*|*"off"*)
            echo "AVISO: Funnel NO está sirviendo, así que desde fuera de la tailnet"
            echo "       no se llega. Los comandos están en despliegue/README.md, paso 3."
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
echo "Si es la primera vez, crea tu usuario del panel:"
echo "  sudo -u nitr0s nitr0sd -db /var/lib/nitr0s/nitr0s.db -add-user <usuario>"
echo "y sigue en el paso 3 de despliegue/README.md."
