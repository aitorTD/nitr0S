#!/bin/sh
# Compila el núcleo y las aplicaciones de nitr0S a WebAssembly: web/publico/nitr0s.wasm.
# Basta un clang que sepa wasm32 (el de macOS sabe) y python3.
set -eu
cd "$(dirname "$0")"
F=../../firmware
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
OPC="--target=wasm32 -mcpu=mvp -std=gnu11 -Oz -nostdlibinc -Icabeceras -DNITR0S_VERSION=\"$(cat ../../VERSION)\" -Wno-unused-function"
NUCLEO=$(make -s -C "$F" -f - lista <<'M'
include Makefile
lista:
	@echo $(NUCLEO) $(APPS)
M
)
for f in $NUCLEO; do
  echo "$F/$f"
done | xargs -P 8 -I{} sh -c 'clang '"$(printf %s "$OPC" | sed 's/"/\\"/g')"' -c "$1" -o "$2/o$(echo "$1" | tr / _).o"' _ {} "$T"
# Las noticias de muestra son inventadas: en una página pública no pueden ir firmadas por medios de verdad.
sed -e 's/"Granada Hoy · /"Barrio · /' -e 's/"AEMET · /"El tiempo · /' -e 's/"BOE · /"Empleo · /' \
    -e 's/"El País · /"Cultura · /' -e 's/"Ideal · /"Transporte · /' "$F/sim/almacen_falso.c" > "$T/almacen_falso.c"
clang $OPC -I"$F/sim" -c "$T/almacen_falso.c" -o "$T/almacen_falso.o"
clang $OPC -c puente.c -o "$T/puente.o"
clang $OPC -fno-builtin -c libc.c -o "$T/libc.o"
python3 enlazar.py ../publico/nitr0s.wasm "$T"/*.o
