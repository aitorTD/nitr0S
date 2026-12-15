#!/bin/sh
# Primer día con el aparato: la fase de SOLO LECTURA, ejecutada de una vez.
#
# Esto es el §15 del brief, fases 1 y 2, hecho guion para que no se salte un
# paso ni se escriba nada por descuido:
#
#   8.  ¿Los pines pogo dan USB nativo? (VID 0x303A)
#   9.  ¿Qué chip es, qué flash tiene y cuál es su MAC?
#   10. Los eFuses. EL SÍ O NO DEL PRIMER DÍA.
#
# NO HACE EL PASO 11 (la copia de la flash) a propósito: ese tarda y conviene
# mirarlo mientras pasa. Este guion te deja en condiciones de decidir si
# hacerlo, que es otra cosa.
#
# ESTE GUION NO ESCRIBE NADA EN EL APARATO. Ni un byte. Las dos reglas duras
# del brief —nunca `espefuse burn_*`, nunca `erase_flash`— se cumplen aquí por
# construcción: no aparecen. Si alguna vez las añades, deja de ser este guion.
#
# Uso:  sh herramientas/primer-dia.sh [carpeta-del-informe]
#
# Deja un informe con fecha. Archívalo: es la línea base de esta unidad y el
# brief lo pide por escrito (§14, dossier de hardware).

set -u

SALIDA="${1:-informes-aparato}"
mkdir -p "$SALIDA"
FECHA="$(date +%Y-%m-%d-%H%M)"
INF="$SALIDA/primer-dia-$FECHA.txt"

# Todo lo que se imprime va también al informe.
exec 3>&1
di() { printf '%s\n' "$*" | tee -a "$INF" >&3; }
titulo() { di ""; di "== $* =="; }

di "nitr0S — primer día con el aparato"
di "fecha: $(date)"
di "equipo: $(uname -srm)"

# --- Paso 8: ¿enumera, y como qué? -------------------------------------------
titulo "8. ¿Qué ve el Mac por los pines pogo?"

# Los puertos serie se miran ANTES de concluir nada, porque son la segunda
# fuente y la que desmiente a la primera. Un `system_profiler` que falla o
# devuelve vacío es indistinguible de «no hay nada conectado» si no se
# contrasta, y esa confusión ya dio un diagnóstico falso: el guion dijo «no
# enumera nada» tres líneas antes de imprimir un /dev/cu.usbmodem.
PUERTOS="$(ls /dev/cu.* 2>/dev/null | grep -v -i 'bluetooth\|debug-console' || true)"
PUERTO="$(printf '%s\n' "$PUERTOS" | head -1)"
# En macOS el nombre dice de qué tipo es, y eso ya responde media pregunta:
#   cu.usbmodem…      USB nativo (CDC): el chip habla USB él mismo
#   cu.wchusbserial…  CH340        ) puentes UART: se flashea, pero no hay
#   cu.usbserial-…    FTDI, CP210x ) JTAG ni depuración por USB
TIPO_PUERTO="ninguno"
case "$PUERTOS" in
    *usbmodem*) TIPO_PUERTO="nativo" ;;
    *wchusbserial*|*usbserial*) TIPO_PUERTO="puente" ;;
esac

if command -v system_profiler >/dev/null 2>&1; then
    # Sin tragarse los errores: un fallo aquí hay que verlo, no confundirlo
    # con una ausencia.
    USB="$(system_profiler SPUSBDataType 2>&1)"
    printf '%s\n' "$USB" >> "$INF"
    # Tercera fuente. system_profiler a veces no lista un aparato que ioreg sí
    # ve, y en los Mac de Apple Silicon hay que preguntar por IOUSBHostDevice:
    # el plano IOUSB de siempre está vacío ahí y no significa nada.
    if command -v ioreg >/dev/null 2>&1; then
        IOREG="$(ioreg -r -c IOUSBHostDevice -l -w 0 2>&1)"
        printf '%s\n' "$IOREG" >> "$INF"
        USB="$USB
$IOREG"
    fi
    # ioreg imprime los identificadores en DECIMAL: 0x303a son 12346. Buscar
    # solo la forma hexadecimal es no encontrarlo en la mitad de las fuentes.
    if printf '%s' "$USB" | grep -qiE '0x303a|"idVendor" *= *12346'; then
        di "ESPRESSIF ENUMERADO. Vendor ID 0x303a: el ESP32-S3 habla USB él"
        di "mismo por los pogo, sin chip intermedio. Es la respuesta que el"
        di "paso 8 quería: esptool sin hardware extra."
        di ""
        # La prueba se busca con EL MISMO patrón que la decisión. Antes la
        # decisión admitía el decimal de ioreg y la prueba solo el hexadecimal,
        # así que el guion afirmaba haber visto algo y no enseñaba nada: la
        # peor forma de tener razón.
        di "Lo que se ha visto:"
        printf '%s' "$USB" | grep -iE -B 2 -A 6 '0x303a|"idVendor" *= *12346' \
            | sed 's/^/    /' | tee -a "$INF" >&3

        # El PRODUCTO dice en qué modo está, y eso cambia qué se puede hacer
        # ahora mismo.
        PID="$(printf '%s' "$USB" | grep -iE 'idProduct|Product ID' | head -3)"
        di ""
        di "Identificador de producto:"
        printf '%s\n' "${PID:-    (no se ha podido leer)}" | sed 's/^/    /' | tee -a "$INF" >&3

        # ¿Está haciendo de DISCO? Es el caso que explica «Espressif enumerado
        # y ningún puerto serie», y resultó ser el de este aparato: el firmware
        # de fábrica monta la microSD por USB. Un volumen FAT sin etiqueta sale
        # en el Finder como «NO NAME».
        VOLS=""
        if command -v diskutil >/dev/null 2>&1; then
            VOLS="$(diskutil list external 2>&1)"
            printf '%s\n' "$VOLS" >> "$INF"
        fi
        if printf '%s' "$VOLS" | grep -qiE '/dev/disk'; then
            di ""
            di "*** Y ESTÁ HACIENDO DE DISCO. ***"
            di ""
            printf '%s\n' "$VOLS" | sed 's/^/    /' | tee -a "$INF" >&3
            di ""
            di "El aparato expone almacenamiento masivo por USB: casi seguro la"
            di "microSD. Eso responde solo una pregunta que venía con"
            di "consecuencias grandes —si hay que sacar la tarjeta a mano para"
            di "poner datos, la historia de sincronización se cae—, y además"
            di "deja el camino de recuperación por SD al alcance de un copiar"
            di "y pegar."
            di ""
            di "Lo primero es MIRAR, no escribir:"
            di "    ls -la /Volumes/*/"
            di "    diskutil info /dev/diskN          # tamaño: dice si es la SD"
            di ""
            di "Y copiar lo que haya a un sitio seguro antes de tocarlo. Puede"
            di "llevar datos de fábrica que no estén en ningún otro sitio."
            di ""
            di "Esto NO es el modo descarga, así que los pasos 9 y 10 siguen"
            di "pendientes: para esos hace falta que enumere como puerto serie."
        elif [ -z "$PUERTOS" ]; then
            di ""
            di "*** PERO NO HAY PUERTO SERIE. ***"
            di ""
            di "Un aparato Espressif enumerado SIN /dev/cu.* está hablando USB"
            di "en un modo que no es serie. Lo que toca es mirar qué producto"
            di "es —la línea de arriba— porque eso dice en qué modo está y con"
            di "qué herramienta se le habla. En un ESP32-S3, 0x1001 es el"
            di "puerto serie-JTAG y debería dar /dev/cu.*; otro identificador"
            di "suele ser un modo de descarga por USB-OTG, al que NO se llega"
            di "con --port."
            di ""
            di "Para verlo entero, legible, y poder buscarlo:"
            di "    system_profiler SPUSBDataType | grep -B 4 -A 10 -i 0x303a"
        fi
    elif printf '%s' "$USB" | grep -qiE '0x1a86|ch34|cp210|ftdi|0x10c4|0x0403'; then
        di "PUENTE UART (CH340, CP210x o FTDI). Se puede flashear, pero no hay"
        di "JTAG ni depuración por USB. Es la respuesta intermedia."
        printf '%s' "$USB" | grep -iE -A 3 '0x1a86|ch34|cp210|ftdi|0x10c4|0x0403' | sed 's/^/    /' | tee -a "$INF" >&3
    elif [ "$TIPO_PUERTO" = "nativo" ]; then
        # Esto es el caso que el guion diagnosticaba mal. El puerto existe y
        # se llama usbmodem, así que hay USB nativo aunque system_profiler no
        # lo haya dicho: lo que falta es el identificador del fabricante, no
        # el aparato.
        di "USB NATIVO, por el nombre del puerto ($PUERTO)."
        di ""
        di "En macOS «usbmodem» está reservado a los aparatos que hablan USB"
        di "ellos mismos; un puente CH340 o FTDI se llamaría de otra forma. Así"
        di "que los pogo llevan datos y no hay chip intermedio."
        di ""
        di "Lo que NO sabemos todavía es de quién es ese USB, y cambia poco pero"
        di "conviene saberlo: si es el USB-Serial-JTAG de la ROM (VID 0x303A)"
        di "tienes además JTAG; si es un CDC del firmware de fábrica, el puerto"
        di "desaparecerá al entrar en modo descarga y saldrá otro. Para verlo:"
        di "    ioreg -r -c IOUSBHostDevice -l -w 0 | grep -iE 'idVendor|idProduct|USB (Vendor|Product) Name'"
        di "    system_profiler SPUSBDataType"
        di ""
        di "(El plano IOUSB de toda la vida está VACÍO en los Mac de Apple"
        di "Silicon; ahí los aparatos cuelgan de IOUSBHostDevice. Si lo"
        di "pruebas con «ioreg -p IOUSB» no sale nada, y no significa nada.)"
        di ""
        di "Pero esto es secundario: saber de quién es el USB no cambia lo que"
        di "hay que hacer ahora, que es el paso 10."
    elif [ "$TIPO_PUERTO" = "puente" ]; then
        di "PUENTE UART, por el nombre del puerto ($PUERTO). Se flashea, pero"
        di "no hay JTAG ni depuración por USB."
    else
        di "NO ENUMERA NADA RECONOCIBLE."
        di ""
        di "Antes de concluir que los pogo son solo alimentación, descarta lo barato:"
        di "  · ¿Está encendido el aparato? Un ESP32 dormido no enumera."
        di "  · ¿El cable es de DATOS? Muchos cables de carga no llevan D+ y D-,"
        di "    y es la causa número uno de este síntoma."
        di "  · ¿Los contactos pogo están alineados y limpios? Muévelo y repite."
        di "  · Prueba otro puerto del Mac, sin hub por medio."
        di ""
        di "Si tras eso sigue sin aparecer, el paso 8 del brief ya dice qué"
        di "significa: solo alimentación, y soldar pasa a ser obligatorio."
    fi
else
    di "(sin system_profiler: esto no es un Mac; el guion es para macOS)"
fi

titulo "Puertos serie que hay ahora"
# En macOS el aparato sale aquí y NO en el Finder: es un puerto, no un disco.
if [ -n "$PUERTOS" ]; then
    printf '%s\n' "$PUERTOS" | sed 's/^/    /' | tee -a "$INF" >&3
else
    di "    (ninguno)"
fi

# --- esptool: solo si está, y solo lo que lee --------------------------------
ESPTOOL=""
for c in esptool esptool.py; do command -v "$c" >/dev/null 2>&1 && { ESPTOOL="$c"; break; }; done
ESPEFUSE=""
for c in espefuse espefuse.py; do command -v "$c" >/dev/null 2>&1 && { ESPEFUSE="$c"; break; }; done

if [ -z "$ESPTOOL" ]; then
    titulo "9 y 10. esptool"
    di "No está instalado. Se instala sin tocar el aparato:"
    di "    brew install esptool"
    di ""
    di "En un Mac con Homebrew, «pip install --user» NO funciona: lo corta la"
    di "PEP 668 («externally-managed-environment»), y pipx tampoco viene de"
    di "serie. La fórmula de brew trae esptool y espefuse ya en el PATH, que es"
    di "lo que este guion busca."
    di ""
    di "Sin Homebrew, un entorno virtual y luego ejecutarlos por su ruta:"
    di "    python3 -m venv ~/.venvs/esptool"
    di "    ~/.venvs/esptool/bin/pip install esptool"
    di "    export PATH=\"$HOME/.venvs/esptool/bin:$PATH\"   # para que este guion los vea"
    di ""
    di "Los pasos 9 y 10 quedan pendientes. El 10 —los eFuses— es el sí o no"
    di "del primer día, así que conviene no dejarlo para mañana."
else
    titulo "9. Qué chip es (solo lectura)"
    if [ -z "$PUERTO" ]; then
        di "No hay ningún puerto serie AHORA MISMO, así que no hay nada que"
        di "preguntar. Los pasos 9 y 10 quedan pendientes."
        di ""
        di "Si antes sí había uno, el aparato se ha dormido o el contacto pogo"
        di "se ha movido: un ESP32 dormido apaga el USB y desaparece del Mac."
        di "Despiértalo y vuelve a mirar, o mejor, métele en modo descarga de"
        di "ROM, que es un estado en el que se queda despierto y quieto."
        di ""
        di "Para cazarlo sin tener que adivinar el momento:"
        di "    sh herramientas/esperar-puerto.sh"
        di ""
    else
    di "Para esto el aparato tiene que estar en MODO DESCARGA de ROM: GPIO0 a"
    di "tierra mientras se reinicia. Si falla, prueba cada botón y cada pareja"
    di "plausible mientras lo conectas (paso 9 del brief)."
    di ""
    # esptool 5 renombró los subcomandos a guion medio y dejó el guion bajo
    # como alias con aviso de obsoleto. Se usa el nuevo y se cae al viejo, para
    # que esto valga igual en un Mac con la fórmula de brew (5.x) y en una
    # instalación antigua (4.x).
    for par in "chip-id chip_id" "flash-id flash_id"; do
        nuevo_sub="${par% *}"; viejo_sub="${par#* }"
        di "--- $ESPTOOL $nuevo_sub"
        if [ -n "$PUERTO" ]; then set -- --port "$PUERTO"; else set --; fi
        SALIDA_SUB="$("$ESPTOOL" "$@" "$nuevo_sub" 2>&1)"
        case "$SALIDA_SUB" in
            *"invalid choice"*|*"unrecognized arguments"*|*"No such command"*)
                SALIDA_SUB="$("$ESPTOOL" "$@" "$viejo_sub" 2>&1)" ;;
        esac
        printf '%s\n' "$SALIDA_SUB" | tee -a "$INF" >&3
    done
    fi

    titulo "10. Los eFuses — EL SÍ O NO DEL PRIMER DÍA"
    if [ -z "$ESPEFUSE" ]; then
        di "espefuse no está. Viene con esptool; revisa la instalación."
        di ""
        di "*** EL PASO 10 NO SE HA HECHO. ***"
    elif [ -z "$PUERTO" ]; then
        # Sin puerto no se ejecuta siquiera. espefuse EXIGE --port, y lanzarlo
        # sin él devuelve un error de uso que no se parece en nada a un
        # resumen de eFuses… salvo para un grep que solo busca lo malo.
        di "No hay ningún puerto serie, así que no hay a quién preguntar."
        di ""
        di "*** EL PASO 10 NO SE HA HECHO. ***"
        di "Esto NO quiere decir que los eFuses estén bien: quiere decir que"
        di "no se han leído. Vuelve cuando el aparato enumere."
    else
        RES="$("$ESPEFUSE" --port "$PUERTO" summary 2>&1)"
        printf '%s\n' "$RES" | tee -a "$INF" >&3
        di ""
        di "--- Lectura de lo anterior:"
        # ANTES DE INTERPRETAR, COMPROBAR QUE HAY ALGO QUE INTERPRETAR.
        #
        # Este guion llegó a decir «no se ven los bits que matan el proyecto»
        # sobre un mensaje de error de uso de espefuse. Un grep que solo busca
        # lo malo calla igual ante un resumen limpio que ante un fallo, y esas
        # dos cosas son lo contrario la una de la otra. Sobre la única
        # comprobación capaz de matar el proyecto, el silencio no puede
        # significar «todo bien».
        if ! printf '%s' "$RES" | grep -qiE 'MAC|WR_DIS|RD_DIS|SECURE_BOOT_EN'; then
            di "  *** NO SE HA PODIDO LEER NADA. ***"
            di "  La salida de arriba no es un resumen de eFuses: es un fallo."
            di "  Lo más probable es que el aparato no esté en modo descarga o"
            di "  que el puerto se haya ido. EL PASO 10 SIGUE PENDIENTE, y no"
            di "  saber no es lo mismo que estar bien."
        elif printf '%s' "$RES" | grep -qiE 'SECURE_BOOT_EN *\(?[^)]*\)? *= *True|SECURE_BOOT_EN.*\b1\b'; then
            di "  *** SECURE_BOOT_EN está quemado. ***"
            di "  El firmware propio NO puede arrancar en esta unidad y no hay"
            di "  forma de desquemarlo. El proyecto está muerto en este aparato."
            di "  Para aquí y no escribas nada."
        elif printf '%s' "$RES" | grep -qiE 'DIS_DOWNLOAD_MODE.*True|ENABLE_SECURITY_DOWNLOAD.*True'; then
            di "  Modo descarga limitado o cerrado. No hay copia posible, y la"
            di "  primera escritura es una puerta de un solo sentido. El brief"
            di "  pide aceptarlo POR ESCRITO antes de seguir."
        else
            di "  No se ven los bits que matan el proyecto. Míralo tú también:"
            di "  SECURE_BOOT_EN, DIS_DOWNLOAD_MODE, DIS_USB_SERIAL_JTAG,"
            di "  DIS_USB_JTAG, HARD_DIS_JTAG, SPI_BOOT_CRYPT_CNT,"
            di "  ENABLE_SECURITY_DOWNLOAD. Son de un solo sentido y de una sola"
            di "  escritura: esta lectura es la línea base de la unidad."
        fi
    fi
fi

# --- Lo que viene después, dicho aquí para que no se salte -------------------
titulo "Lo siguiente, y en este orden"
di "11. La COPIA de la flash, que es el último paso reversible:"
di "      ${ESPTOOL:-esptool} --port \"${PUERTO:-/dev/cu.usbmodemXXX}\" read-flash 0 <tamaño_real> fabrica.bin"
di "    Dos veces, a dos velocidades, y comparar SHA-256. Si los dos volcados"
di "    no coinciden, el contacto pogo no es fiable: parar y arreglarlo. Una"
di "    copia corrupta es peor que no tener copia, porque da falsa confianza."
di ""
di "12. Verificar antes de confiar: byte 0 = 0xE9, tabla de particiones en"
di "    0x8000, y archivar nvs y phy_init APARTE —son la calibración de radio"
di "    de ESTA unidad y no se recuperan del volcado de nadie más—. Tres"
di "    copias fuera del aparato: Mac, Pi y nube."
di ""
di "NADA ESCRIBE EN LA FLASH HASTA QUE EL PASO 11 ESTÉ HECHO Y VERIFICADO."
di "Eso incluye el flasher web de CrossPoint, que es el clic más tentador y"
di "el que descartaría en silencio la única copia del firmware de fábrica."
di ""
di "Informe guardado en: $INF"
