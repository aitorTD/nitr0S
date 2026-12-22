#!/bin/sh
# Trae la copia de seguridad de la Pi. Se ejecuta EN EL MAC.
#
#   ./copia.sh usuario@pi              una, ahora
#   ./copia.sh --cada-dia usuario@pi   una ahora y luego una al día
#   ./copia.sh --quitar                deja de hacerlas; las que hay se quedan
set -eu
umask 077

COPIAS="${NITR0S_COPIAS:-$HOME/nitr0S-copias}"
NOMBRE=com.nitr0s.copia
PLIST="$HOME/Library/LaunchAgents/$NOMBRE.plist"
# Fuera del Escritorio: launchd no puede leer lo que hay en él.
CASA="$HOME/Library/Application Support/nitr0s"

una() {
    mkdir -p "$COPIAS"
    hoy="$COPIAS/nitr0s-$(date +%Y-%m-%d).db.gz"
    tmp="$(mktemp -d)"
    trap 'rm -rf "${tmp:?}"' EXIT INT TERM
    ssh -o BatchMode=yes -o ConnectTimeout=20 "$1" \
        'sudo -n -u nitr0s /usr/local/sbin/nitr0s-copia' > "$tmp/c.db.gz" || {
        echo "la Pi no ha dado la copia" >&2; return 1; }

    # Una copia que no se ha abierto no es una copia.
    gunzip -c "$tmp/c.db.gz" > "$tmp/c.db" || return 1
    [ "$(sqlite3 "$tmp/c.db" 'PRAGMA integrity_check')" = ok ] || {
        echo "la copia ha llegado rota" >&2; return 1; }
    [ "$(sqlite3 "$tmp/c.db" 'SELECT (SELECT COUNT(*) FROM device_secrets)+(SELECT COUNT(*) FROM users)+(SELECT COUNT(*) FROM sessions)')" = 0 ] || {
        echo "la copia trae secretos: no la guardo" >&2; return 1; }
    n="$(sqlite3 "$tmp/c.db" 'SELECT COUNT(*) FROM ops')"
    [ "$n" -gt 0 ] || { echo "la copia está vacía: no la guardo" >&2; return 1; }

    mv -f "$tmp/c.db.gz" "$hoy" || return 1
    podar
    echo "$(date '+%F %T') $hoy: $n operaciones, $(sqlite3 "$tmp/c.db" 'SELECT COUNT(*) FROM events') registros, $(du -h "$hoy" | cut -f1)"
}

# Las treinta últimas y la primera de cada mes. Solo toca ficheros con su nombre.
podar() {
    mes=
    ls "$COPIAS" | grep -E '^nitr0s-[0-9]{4}-[0-9]{2}-[0-9]{2}\.db\.gz$' | sort > "$tmp/todas"
    sobran=$(($(wc -l < "$tmp/todas") - 30))
    while [ "$sobran" -gt 0 ] && read -r f; do
        sobran=$((sobran - 1))
        este="$(echo "$f" | cut -c8-14)"
        if [ "$este" = "$mes" ]; then rm -f "${COPIAS:?}/${f:?}"; fi
        mes="$este"
    done < "$tmp/todas"
}

# Lo que llama launchd cada tres horas: si ya está la de hoy, nada.
turno() {
    [ ! -f "$COPIAS/nitr0s-$(date +%Y-%m-%d).db.gz" ] || return 0
    ( una "$1" ) && return 0
    # Un aviso al día, y solo si ya va una semana.
    [ -z "$(find "$COPIAS" -name 'nitr0s-*.db.gz' -mtime -7 2>/dev/null | head -1)" ] || return 0
    [ "$(cat "$CASA/avisado" 2>/dev/null)" != "$(date +%F)" ] || return 0
    date +%F > "$CASA/avisado"
    osascript -e 'display notification "Lleva una semana sin poder copiar la Pi." with title "nitr0S"' || true
}

case "${1:-}" in
--turno)
    turno "$2" ;;
--quitar)
    launchctl bootout "gui/$(id -u)/$NOMBRE" 2>/dev/null || true
    rm -f "${PLIST:?}"
    echo "ya no se hacen; las que hay siguen en $COPIAS" ;;
--cada-dia)
    PI="${2:?uso: ./copia.sh --cada-dia usuario@pi}"
    case "$PI" in -*|*[!A-Za-z0-9@._-]*) echo "«$PI» no parece usuario@host" >&2; exit 2 ;; esac
    # Primero una, a la vista: si no sale, no se deja programado algo que no funciona.
    una "$PI"
    mkdir -p "$CASA" "$HOME/Library/LaunchAgents"
    install -m 0700 "$0" "$CASA/copia.sh"
    cat > "$PLIST" <<FIN
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>$NOMBRE</string>
<key>ProgramArguments</key><array>
<string>/bin/sh</string><string>$CASA/copia.sh</string><string>--turno</string><string>$PI</string>
</array>
<key>StartInterval</key><integer>10800</integer>
<key>RunAtLoad</key><true/>
<key>StandardOutPath</key><string>$CASA/copia.log</string>
<key>StandardErrorPath</key><string>$CASA/copia.log</string>
</dict></plist>
FIN
    launchctl bootout "gui/$(id -u)/$NOMBRE" 2>/dev/null || true
    launchctl bootstrap "gui/$(id -u)" "$PLIST"
    echo "programada: una al día, en $COPIAS" ;;
""|-*)
    echo "uso: ./copia.sh [--cada-dia] usuario@pi  |  ./copia.sh --quitar" >&2; exit 2 ;;
*)
    una "$1" ;;
esac
