#!/bin/sh
# aparato.sh — la sesión con el Xteink, en un solo comando.
#
# Existe porque la tarde del 15 de diciembre se perdieron dos viajes al
# aparato por cosas que no eran del aparato: una ruta de ejemplo que se pegó
# tal cual y no existía, y un `git pull` que nunca llegó a correr, así que se
# grabó una compilación vieja sin que nada lo dijera. Las dos se arreglan
# igual: que el procedimiento sea UN comando que comprueba antes de escribir.
#
# Reglas que este guion hace cumplir, no solo documenta:
#
#   * NUNCA escribe en app0. Es la única copia arrancable del firmware de
#     fábrica que hay en el aparato.
#   * NUNCA borra la flash entera. Ahí vive el `nvs` con la calibración de
#     radio de ESTA unidad, que no se recupera del volcado de nadie.
#   * NUNCA toca el gestor de arranque ni la tabla de particiones.
#   * NUNCA quema un eFuse.
#   * Antes de cambiar lo que arranca, comprueba que hay marcha atrás: el
#     `otadata.bin` del respaldo, con el tamaño correcto.
#
# Uso:
#   herramientas/aparato.sh estado        qué hay enchufado y qué arranca
#   herramientas/aparato.sh respaldo      vuelca la flash y verifica
#   herramientas/aparato.sh fabrica       vuelve al firmware de fábrica
#   herramientas/aparato.sh diagnostico   compila y arranca el diagnóstico
#   herramientas/aparato.sh nitr0s        compila y arranca nitr0S
#   herramientas/aparato.sh publicar usuario@pi
#                                         compila nitr0S y lo deja en la Pi: el aparato se
#                                         lo baja solo y se pone desde Ajustes, sin cable
#   herramientas/aparato.sh consola [qué]  se engancha a la consola serie
#                                         (qué: nitr0s —por omisión— o diagnostico)
#   herramientas/aparato.sh pantallas     la consola, guardando las pantallas
#   herramientas/aparato.sh botones       escucha qué pata es cada tecla
#   herramientas/aparato.sh medir         cuánto tarda en todo, pulsándose solo
#
# Variables:
#   PUERTO=/dev/cu.usbmodemXXXX   si hay más de uno, o si no lo adivina
#   RESPALDO=~/Desktop/nitr0S-respaldo-flash   dónde está la marcha atrás

set -eu

RAIZ=$(cd "$(dirname "$0")/.." && pwd)
RESPALDO=${RESPALDO:-$HOME/Desktop/nitr0S-respaldo-flash}
DIAG="$RAIZ/firmware/esp32/diagnostico"
NITROS="$RAIZ/firmware/esp32/nitr0s"

# Las direcciones de la tabla REAL del aparato (dossier F-27). Están aquí y no
# en cada comando para que no haya dos sitios donde equivocarse.
OTADATA_OFF=0xe000
APP1_OFF=0x7f0000    # app0 (0x10000) no aparece aquí a propósito: no se escribe

rojo()  { printf '\033[31m%s\033[0m\n' "$*" >&2; }
verde() { printf '\033[32m%s\033[0m\n' "$*"; }
gris()  { printf '\033[90m%s\033[0m\n' "$*"; }
titulo(){ printf '\n\033[1m== %s ==\033[0m\n' "$*"; }

morir() { rojo "ERROR: $*"; exit 1; }

# --- esptool -----------------------------------------------------------------
#
# Se busca en este orden y se dice CUÁL se usa: en el Mac del autor conviven
# el de Homebrew y el del entorno de ESP-IDF, y no siempre son la misma
# versión. En v5 los subcomandos llevan guion —`chip-id`, `write-flash`— y las
# formas con guion bajo son alias que ya avisan de que están obsoletas.
# Se busca CUANDO HACE FALTA y no al cargar el guion. Buscarlo arriba hacía
# que `aparato.sh` a secas —que solo quiere enseñar la ayuda— muriera diciendo
# que falta esptool, que no es el problema de quien pide ayuda.
necesita_esptool() {
    if [ -n "${ESPTOOL:-}" ]; then return; fi
    if command -v esptool >/dev/null 2>&1; then ESPTOOL=esptool; return; fi
    if command -v esptool.py >/dev/null 2>&1; then ESPTOOL=esptool.py; return; fi
    morir "no encuentro esptool. Carga ESP-IDF en esta terminal:
       . ~/esp/esp-idf/export.sh"
}

# --- El puerto ---------------------------------------------------------------
#
# Se leen los puertos PRIMERO y se concluye después. Al revés —concluir y
# luego imprimir— fue como un guion anterior llegó a decir «NO ENUMERA NADA» y
# tres líneas más abajo imprimir el puerto que sí había.
busca_puerto() {
    if [ -n "${PUERTO:-}" ]; then
        [ -e "$PUERTO" ] || morir "PUERTO=$PUERTO no existe"
        echo "$PUERTO"; return
    fi

    # SE ESPERA AL PUERTO, no se exige.
    #
    # Aquí ponía que «con nuestro firmware el puerto está siempre». Es falso y
    # costó media noche: nuestro firmware hace su trabajo en unos nueve
    # segundos y se va a sueño profundo, y un ESP32 dormido apaga el USB y
    # desaparece del Mac. El puerto es una VENTANA, igual que con el firmware
    # de fábrica, solo que de nueve segundos en vez de uno.
    #
    # Eso hacía imposible flashear a mano con otra persona al otro lado del
    # teclado: para cuando el comando llegaba, el aparato ya dormía. Se
    # intentó cinco veces seguidas y falló cinco veces.
    #
    # Así que se espera. Lanzas esto, enchufas cuando quieras, y flashea solo.
    # Con ESPERA=0 se recupera el comportamiento viejo de rendirse al momento.
    espera="${ESPERA:-180}"
    avisado=0
    fin=$(( $(date +%s) + espera ))
    while :; do
        # macOS usa /dev/cu.usbmodem*; Linux /dev/ttyACM*.
        encontrados=$(ls /dev/cu.usbmodem* /dev/ttyACM* 2>/dev/null || true)
        n=$(printf '%s\n' "$encontrados" | grep -c . || true)
        [ "$n" -gt 0 ] && break
        [ "$(date +%s)" -ge "$fin" ] && break
        if [ "$avisado" -eq 0 ]; then
            gris "esperando al aparato (${espera}s)... ENCHÚFALO AHORA." >&2
            avisado=1
        fi
        sleep 1
    done

    if [ "$n" -eq 0 ]; then
        rojo "No apareció ningún puerto serie en ${espera}s."
        gris "  · ¿Está el cable en los pines pogo y no solo cargando?"
        gris "  · Con el firmware de FÁBRICA corriendo, el USB monta la tarjeta"
        gris "    y NO hay puerto serie (dossier F-18)."
        gris "  · Con el nuestro, el puerto dura lo que el aparato tarda en"
        gris "    dormirse. Desenchufa y vuelve a enchufar con esto corriendo."
        exit 1
    fi
    if [ "$n" -gt 1 ]; then
        rojo "Hay más de un puerto; elige uno con PUERTO=..."
        printf '%s\n' "$encontrados" >&2
        exit 1
    fi
    printf '%s\n' "$encontrados"
}

# --- El respaldo, que es la marcha atrás -------------------------------------
#
# Se comprueba ANTES de escribir nada, no después. Un respaldo que no está es
# un motivo para no empezar, no una sorpresa para el final.
comprueba_respaldo() {
    [ -d "$RESPALDO" ] || morir "no está el respaldo en $RESPALDO (ponlo con RESPALDO=...)"
    f="$RESPALDO/otadata.bin"
    [ -f "$f" ] || morir "falta $f, que es la marcha atrás entera"
    n=$(wc -c < "$f" | tr -d ' ')
    [ "$n" = "8192" ] || morir "$f mide $n bytes y tiene que medir 8192"
    verde "marcha atrás lista: $f (8192 bytes)"
}

# --- Que lo que se graba sea lo que se acaba de compilar ---------------------
#
# El fallo del 15 de diciembre: se grabó un binario de una compilación
# anterior porque el `git pull` no llegó a correr. Aquí el binario se compila
# en este mismo comando y se dice su fecha y su tamaño antes de escribirlo.
# $1 = carpeta del proyecto, $2 = nombre del .bin, $3 = cómo llamarlo al hablar
compila_app() {
    [ -n "${IDF_PATH:-}" ] || morir "ESP-IDF no está en el entorno. Corre antes: . ~/esp/esp-idf/export.sh"
    command -v idf.py >/dev/null 2>&1 || morir "no encuentro idf.py aunque IDF_PATH está puesto"
    # EL sdkconfig NO ESTÁ EN GIT, y ESP-IDF solo lee sdkconfig.defaults cuando
    # el sdkconfig NO existe: si existe gana él, valor por valor. O sea que
    # cambiar sdkconfig.defaults no cambia absolutamente nada hasta que alguien
    # borra el sdkconfig a mano.
    #
    # Eso ya pasó y costó una tarde de medidas inútiles: el contenedor compilaba
    # con IN_CONTENT_LEN=8192 y búfer dinámico, el Mac con 16384 y sin él, los
    # dos desde el mismo commit, cada uno con un sdkconfig congelado en un
    # pasado distinto de sdkconfig.defaults. Lo que se medía en un sitio no
    # valía en el otro, y nada lo decía.
    #
    # Así que si los defaults son más nuevos, el sdkconfig se aparta y se
    # rehace. Se pierde lo que se haya tocado con menuconfig sin escribirlo en
    # los defaults, que es justo lo que no debería existir.
    if [ -f "$1/sdkconfig" ] && [ "$1/sdkconfig.defaults" -nt "$1/sdkconfig" ]; then
        titulo "sdkconfig.defaults es más nuevo que sdkconfig"
        gris "Rehago la configuración desde los defaults, que son los que están"
        gris "en git. El sdkconfig de antes queda en sdkconfig.viejo."
        mv "$1/sdkconfig" "$1/sdkconfig.viejo"
    fi
    # El target NO se da por supuesto. Un `idf.py build` a secas sobre un
    # proyecto sin configurar crea el sdkconfig con el target POR DEFECTO de
    # ESP-IDF, que es `esp32` a secas, y entonces la compilación falla por
    # sitios que no parecen tener nada que ver con el target: en el ESP32
    # original no existe ESP_EXT1_WAKEUP_ANY_LOW, por ejemplo. Pasó la primera
    # vez que se grabó esto de verdad, y costó dos compilaciones enteras
    # averiguarlo.
    #
    # Se comprueba antes de llamar porque `set-target` hace un fullclean: si
    # el target ya está bien, tirarlo sería tirar la compilación entera.
    if ! grep -q '^CONFIG_IDF_TARGET="esp32s3"$' "$1/sdkconfig" 2>/dev/null; then
        titulo "fijando el target a esp32s3"
        gris "El sdkconfig no es de esp32s3 (o no existe). Esto borra la"
        gris "configuración y la vuelve a crear desde sdkconfig.defaults."
        ( cd "$1" && idf.py set-target esp32s3 >/dev/null ) \
            || morir "no pude fijar el target esp32s3 en $1"
    fi
    titulo "compilando $3"
    ( cd "$1" && idf.py reconfigure build >/dev/null ) || morir "la compilación falló; córrela a mano en $1"
    BIN="$1/build/$2"
    [ -f "$BIN" ] || morir "compiló pero no está $BIN"
    verde "compilado: $(wc -c < "$BIN" | tr -d ' ') bytes"
    gris "  $BIN"
    # Y de qué commit sale, para que quede dicho en la misma pantalla.
    gris "  commit $(cd "$RAIZ" && git rev-parse --short HEAD) $(cd "$RAIZ" && git status --porcelain | grep -q . && echo '(con cambios sin commitear)' || echo '(limpio)')"
}

# --- Los comandos ------------------------------------------------------------

cmd_estado() {
    necesita_esptool
    P=$(busca_puerto)
    titulo "el aparato"
    gris "puerto: $P"
    "$ESPTOOL" --port "$P" chip-id || morir "no contesta; prueba a desenchufar y enchufar"
    "$ESPTOOL" --port "$P" flash-id || true
    titulo "qué ranura arranca"
    tmp=$(mktemp)
    "$ESPTOOL" --port "$P" read-flash "$OTADATA_OFF" 0x2000 "$tmp" >/dev/null
    python3 "$RAIZ/herramientas/otadata.py" --leer "$tmp" || true
    rm -f "$tmp"
    titulo "la marcha atrás"
    comprueba_respaldo || true
}

cmd_respaldo() {
    necesita_esptool
    P=$(busca_puerto)
    mkdir -p "$RESPALDO"
    titulo "volcando la flash entera (16 MB; tarda unos minutos)"
    "$ESPTOOL" --port "$P" read-flash 0 0x1000000 "$RESPALDO/flash-completa.bin"
    titulo "y las dos piezas que importan por separado"
    "$ESPTOOL" --port "$P" read-flash 0x9000 0x5000 "$RESPALDO/nvs.bin"
    "$ESPTOOL" --port "$P" read-flash "$OTADATA_OFF" 0x2000 "$RESPALDO/otadata.bin"
    titulo "huella"
    ( cd "$RESPALDO" && shasum -a 256 flash-completa.bin nvs.bin otadata.bin )
    rojo "ESTE RESPALDO NO VA AL REPOSITORIO."
    gris "Lleva el firmware de fábrica, las tablas de forma de onda del panel"
    gris "y la contraseña del WiFi en claro (dossier F-19)."
}

cmd_fabrica() {
    necesita_esptool
    P=$(busca_puerto)
    comprueba_respaldo
    titulo "volviendo al firmware de fábrica"
    gris "Se escribe UN fichero de 8 KB en $OTADATA_OFF. app0 no se toca:"
    gris "nunca se tocó, y por eso esto funciona."
    "$ESPTOOL" --port "$P" write-flash "$OTADATA_OFF" "$RESPALDO/otadata.bin"
    verde "hecho. Desenchufa y vuelve a enchufar: arranca el firmware de fábrica."
    gris "Con fábrica corriendo el puerto serie desaparece y se monta la"
    gris "tarjeta: eso es la señal de que ha funcionado, no un fallo."
}

# El grabado es el MISMO para el diagnóstico y para nitr0S, y comparte el
# único paso que cambia lo que arranca. Tenerlo escrito dos veces sería tener
# dos sitios donde equivocarse con el interruptor.
# REINTENTA, porque el aparato no se está quieto.
#
# Nuestro firmware trabaja nueve segundos y se duerme, y al dormirse apaga el
# USB. Entre que busca_puerto ve el nodo y esptool lo abre puede haberse ido, y
# entonces falla con «could not open port» o con «Resource busy» —esto último
# cuando macOS deja el nodo huérfano, que tampoco lo retira siempre—.
#
# Nada de eso es un fallo del aparato ni de esptool: es una carrera. Y a una
# carrera se le gana insistiendo, no razonando. Cada vuelta vuelve a esperar al
# puerto desde cero, así que basta con desenchufar y enchufar otra vez.
con_reintentos() {
    intentos="${INTENTOS:-6}"
    i=1
    while :; do
        if "$@"; then return 0; fi
        if [ "$i" -ge "$intentos" ]; then
            morir "no se pudo hablar con el aparato en $intentos intentos.
       Desenchúfalo, vuelve a enchufarlo y repite el comando."
        fi
        gris "  (intento $i de $intentos falló; el aparato se durmió. Reintentando...)" >&2
        i=$((i + 1))
        P=$(busca_puerto)
        sleep 1
    done
}

graba_en_app1() {
    titulo "escribiendo en app1"
    gris "app1 es la ranura de nitr0S. La de fábrica, app0, no se toca."
    con_reintentos "$ESPTOOL" --port "$1" write-flash "$APP1_OFF" "$BIN"
    titulo "y ahora el interruptor"
    tmp=$(mktemp)
    python3 "$RAIZ/herramientas/otadata.py" 1 > "$tmp"
    con_reintentos "$ESPTOOL" --port "$1" write-flash "$OTADATA_OFF" "$tmp"
    rm -f "$tmp"
    verde "hecho. Reinicia el aparato y engánchate con: $0 consola"
    gris "Para volver: $0 fabrica"
}

cmd_diagnostico() {
    necesita_esptool
    P=$(busca_puerto)
    comprueba_respaldo
    compila_app "$DIAG" nitr0s_diagnostico.bin "el diagnóstico"
    graba_en_app1 "$P"
}

cmd_nitr0s() {
    necesita_esptool
    P=$(busca_puerto)
    comprueba_respaldo
    compila_app "$NITROS" nitr0s.bin "nitr0S"
    graba_en_app1 "$P"
    titulo "qué esperar"
    gris "Si es la primera vez, falta darlo de alta en el servidor:"
    gris "  herramientas/aprovisionar.py usuario@pi --device-id 1 --puerto $P"
    gris "y luego decirle el wifi y la dirección del servidor: $0 consola"
    gris "Eso va a la NVS, no a la tarjeta, y no se vuelve a preguntar."
    gris "Si el panel no arranca, las pantallas salen por la consola en"
    gris "bloques y en base64. Para verlas como imagen: $0 pantallas"
}

# SIN CABLE. Se publica solo lo que está en un commit: la fecha del commit es lo que le dice
# al aparato que es más nueva, y la versión tiene que poder buscarse luego.
#
# Compila en el Mac y no en otro sitio porque la imagen lleva dentro el certificado de la CA
# de casa, que no está en git.
cmd_publicar() {
    [ -n "$1" ] || morir "¿a qué Pi? $0 publicar usuario@pi"
    # Un fichero suelto solo cuenta si está donde se compila.
    ( cd "$RAIZ" && [ -z "$(git status --porcelain --untracked-files=no)" ] &&
        [ -z "$(git status --porcelain -- firmware VERSION)" ] ) \
        || morir "hay cambios sin commit. Solo se publica lo que está en un commit."
    if [ ! -s "$NITROS/main/ca-de-casa.pem" ] ||
        cmp -s "$NITROS/main/ca-de-casa.pem" "$NITROS/main/ca-de-casa.pem.ejemplo"; then
        morir "main/ca-de-casa.pem no es el de tu Pi: ese nitr0S no podría hablar con ella"
    fi
    compila_app "$NITROS" nitr0s.bin "nitr0S"
    titulo "la copia final, ¿toda en la RAM?"
    python3 "$RAIZ/herramientas/en-la-ram.py" "$NITROS/build/nitr0s.elf" \
        || morir "así se colgaría al actualizarse: no se publica"
    titulo "a la Pi"
    # shellcheck disable=SC2029
    ssh "$1" 'sudo -n -u nitr0s /usr/local/sbin/nitr0s-firmware' < "$BIN" \
        || morir "la Pi no lo ha cogido. ¿Está desplegado el servidor con nitr0s-firmware?"
    verde "publicado. El aparato se lo baja al enchufarlo, por la mañana, o al sincronizar a mano."
    gris "Se pone en Ajustes > Versión."
}

# Un python que sepa hablar por el puerto serie. El del sistema casi nunca
# trae pyserial —en el Mac de la primera sesión no lo traía— y el mensaje que
# sale entonces, «No module named serial», no dice qué hacer. El de ESP-IDF sí
# lo trae, así que se busca, y si no hay ninguno se dice la orden exacta.
python_con_serial() {
    if python3 -c "import serial" >/dev/null 2>&1; then
        echo python3; return
    fi
    for py in "$HOME"/.espressif/python_env/*/bin/python; do
        [ -x "$py" ] || continue
        if "$py" -c "import serial" >/dev/null 2>&1; then
            echo "$py"; return
        fi
    done
    morir "no hay ningún python con pyserial. Carga ESP-IDF en esta terminal:
       . ~/esp/esp-idf/export.sh"
}

# `consola [nitr0s|diagnostico]`, por omisión nitr0s, que es lo que está
# grabado desde que hay firmware de verdad.
#
# Cuál importa: idf.py monitor descodifica los backtraces con el ELF del
# proyecto desde el que se lanza. Apuntar al proyecto equivocado no da un
# error, da nombres de función que no son, que es peor.
cmd_consola() {
    cual="${1:-nitr0s}"
    case "$cual" in
        nitr0s)      PROY="$NITROS" ;;
        diagnostico) PROY="$DIAG" ;;
        *) morir "consola: no sé qué es \"$cual\". Usa nitr0s o diagnostico." ;;
    esac
    P=$(busca_puerto)
    titulo "consola serie de $cual (Ctrl-] para salir)"
    gris "Si no sale nada, pulsa el reinicio: lo interesante se imprime al"
    gris "arrancar y el diagnóstico no repite. nitr0S sí: cada vez que pintas."
    if command -v idf.py >/dev/null 2>&1 && [ -n "${IDF_PATH:-}" ]; then
        [ -d "$PROY/build" ] || gris "aviso: $PROY no está compilado; sin símbolos"
        ( cd "$PROY" && idf.py -p "$P" monitor )
    else
        PY=$(python_con_serial)
        gris "sin ESP-IDF; uso $PY -m serial.tools.miniterm"
        gris "sin ESP-IDF no hay descodificación de backtraces."
        "$PY" -m serial.tools.miniterm "$P" 115200
    fi
}

# ESCUCHAR LOS BOTONES. Es el experimento de un minuto que cierra el mapa
# físico del aparato: qué pata es cada tecla del plástico, si GPIO5 y GPIO2
# existen de verdad, y —lo que más falta hace— si el firmware llega a leer el
# botón de encendido.
#
# No hace falta nada en el aparato: botones_vigilar() ya mira las siete patas
# y escribe una línea cada vez que algo cambia. Lo único que faltaba era no
# tener que buscar esas líneas entre todo lo demás.
cmd_botones() {
    P=$(busca_puerto)
    titulo "escuchando los botones (Ctrl-C para salir)"
    cat <<'FIN'
Pulsa UNA tecla cada vez, soltando entre medias, en este orden:

  1. lateral izquierda          5. inferior, la tercera
  2. lateral derecha            6. inferior, la cuarta
  3. inferior, la primera       7. el botón de encendido (una pulsación corta)
  4. inferior, la segunda

Por cada una sale una línea «patas: GPIOn(nombre)» y otra «nada pulsado» al
soltar. Apunta qué GPIO sale con cada tecla: ESO es el mapa de esta unidad.

Si alguna no imprime nada, esa tecla no llega al MCU. Es un resultado, no un
fallo del experimento.
FIN
    printf '
'
    PY=$(python_con_serial)
    # NO se usa `miniterm | grep`. Se intentó y no vale por dos razones:
    # miniterm necesita una terminal de verdad —tiene un hilo que lee del
    # teclado— y sin TTY se muere al instante sin decir por qué; y cuando el
    # aparato se duerme el puerto desaparece y la tubería se acaba. El lector
    # propio reabre el puerto cada vez que el aparato vuelve.
    "$PY" "$RAIZ/herramientas/escuchar-botones.py" "$P" "${SEGUNDOS:-900}" || true
}

# EL BANCO DE MEDIDAS: ver main/medir.h. Graba un nitr0S que se pulsa solo durante un minuto y
# enseña lo que dice. Se compila aparte, y al acabar hay que volver a poner el de verdad.
cmd_medir() {
    necesita_esptool
    P=$(busca_puerto)
    comprueba_respaldo
    titulo "compilando el banco de medidas"
    ( cd "$NITROS" && idf.py -B build-medir -DNITR0S_MEDIR=1 build >/dev/null ) || morir "la compilación falló"
    BIN="$NITROS/build-medir/nitr0s.bin"
    verde "compilado: $(wc -c < "$BIN" | tr -d ' ') bytes"
    graba_en_app1 "$P"
    "$(python_con_serial)" "$RAIZ/herramientas/capturar-arranque.py" "${SEGUNDOS:-90}" "$P" | grep -a "MEDIR\|panel:\|arranque:\|sincronizar al\|abort\|Guru" || true
    rojo "El dispositivo lleva puesto el banco de medidas. Para volver: $0 nitr0s"
}

# La consola guardada a fichero y pasada por el extractor, que es lo que hace
# falta para MIRAR las pantallas en vez de leer bloques de texto. No usa
# `idf.py monitor`: ese se come la salida con su propio formato y lo que hay que
# conservar aquí es el base64 tal cual.
cmd_pantallas() {
    P=$(busca_puerto)
    SESION=${SESION:-sesion-$(date +%Y%m%d-%H%M%S).txt}
    titulo "consola a $SESION (Ctrl-C para parar)"
    gris "Navega el aparato con los botones; cada refresco deja una pantalla."
    gris "Al parar, se extraen a pantalla-NN.pbm."
    PY=$(python_con_serial)
    # El `|| true` es a propósito: Ctrl-C aquí es cómo se termina, no un fallo.
    "$PY" -m serial.tools.miniterm --raw "$P" 115200 | tee "$SESION" || true
    titulo "extrayendo"
    python3 "$RAIZ/herramientas/pantalla.py" "$SESION" || true
}

case "${1:-}" in
    estado)      cmd_estado ;;
    respaldo)    cmd_respaldo ;;
    fabrica)     cmd_fabrica ;;
    diagnostico) cmd_diagnostico ;;
    nitr0s)      cmd_nitr0s ;;
    consola)     shift; cmd_consola "${1:-}" ;;
    pantallas)   cmd_pantallas ;;
    publicar)    cmd_publicar "${2:-}" ;;
    botones)     cmd_botones ;;
    medir)       cmd_medir ;;
    ayuda|-h|--help|"")
        sed -n '/^# Uso:/,/^# *RESPALDO=/p' "$0" | sed 's/^# \{0,1\}//'
        printf '\nCómo se graba, qué no se hace nunca y qué hacer si algo va mal:\n'
        printf '  firmware/esp32/README.md\n'
        [ -z "${1:-}" ] && exit 2
        exit 0
        ;;
    *)
        rojo "No conozco el comando \"$1\"."
        gris "Prueba: $0 ayuda"
        exit 2
        ;;
esac
