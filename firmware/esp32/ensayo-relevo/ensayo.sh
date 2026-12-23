#!/bin/sh
# Ensaya el relevo en el emulador de Espressif, cortes de corriente incluidos.
#   . ~/esp/esp-idf/export.sh && ./ensayo.sh
# Necesita qemu: python3 $IDF_PATH/tools/idf_tools.py install qemu-xtensa
set -eu
cd "$(dirname "$0")"
for l in A B F; do
    LETRA=$l idf.py -B build/$l -DSDKCONFIG=build/sdkconfig-$l -DIDF_TARGET=esp32s3 build > build-$l.log 2>&1 &
done
wait
for l in A B F; do [ -f build/$l/ensayo.bin ] || { tail -20 build-$l.log; exit 1; }; done
python3 ../../../herramientas/en-la-ram.py build/A/ensayo.elf
python3 ensayo.py
