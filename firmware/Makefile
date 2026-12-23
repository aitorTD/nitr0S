# Simulador de escritorio. El núcleo se compila con las mismas opciones
# estrictas que se usarán en el aparato.
CC      ?= gcc
CFLAGS  ?= -std=c11 -pedantic -Wall -Wextra -Werror -O2 -g
# La versión sale de git, no de una constante que alguien olvida subir. Si no
# hay git —un tarball— queda el valor de emergencia de nucleo/version.h.
VERSION := $(shell git rev-parse --short HEAD 2>/dev/null)
NUMERO  := $(shell cat ../VERSION)
ifneq ($(VERSION),)
CFLAGS  += -DNITR0S_VERSION='"$(NUMERO)+$(VERSION)"'
endif
NUCLEO  := nucleo/gfx.c nucleo/vista.c nucleo/fuente.c nucleo/render.c \
           nucleo/maquetas.c nucleo/lanzador.c nucleo/opfmt.c nucleo/fusion.c \
           nucleo/almacen.c nucleo/sha256.c nucleo/sinc.c nucleo/repasos.c nucleo/planificador.c nucleo/autonomia.c nucleo/novedad.c nucleo/arbitro.c nucleo/agenda.c \
           nucleo/fuente_cuerpo.c nucleo/fuente_titulo.c nucleo/fuente_pequena.c \
           nucleo/fuente_reloj.c nucleo/fuente_logo.c nucleo/fuente_pila.c nucleo/fuente_marca.c nucleo/fuente_mes.c nucleo/fuente_mes_titulo.c \
           nucleo/fuente_fuerte.c nucleo/fuente_lectura.c nucleo/lectura.c \
           nucleo/iconos.c nucleo/teclas.c nucleo/portada.c nucleo/teclado.c \
           nucleo/banco.c nucleo/edicion.c nucleo/clima.c nucleo/horario.c nucleo/repetir.c nucleo/calendario.c nucleo/pomodoro.c \
           nucleo/fuente_contador.c
APPS    := apps/listas.c apps/tareas.c apps/tests.c apps/noticias.c apps/clima.c apps/pomodoro.c apps/estado.c \
           apps/horario.c apps/calendario.c apps/libros.c apps/registro.c apps/completar.c
SIM     := sim/main.c sim/muestras.c sim/pbm.c sim/guion.c sim/almacen_falso.c \
           sim/transporte.c sim/sincronizar.c sim/completo.c
PRUEBAS := pruebas/test_nucleo.c sim/muestras.c

.PHONY: todo sim pruebas cruzado arbitro transponer e2e wasm consola limpiar bm8563 tapa epub
todo: sim pruebas arbitro transponer bm8563 tapa epub cruzado

sim: $(NUCLEO) $(APPS) $(SIM)
	$(CC) $(CFLAGS) -o nitr0sim $(NUCLEO) $(APPS) $(SIM)

pruebas: $(NUCLEO) $(APPS) $(PRUEBAS)
	$(CC) $(CFLAGS) -o nitr0test $(NUCLEO) $(APPS) $(PRUEBAS)
	./nitr0test

# La transposición del lienzo al cristal. Se prueba APARTE porque es el único
# trozo del driver del panel que no toca el bus y por tanto se puede correr en
# el ordenador: compara la versión rápida con la obvia.
transponer: esp32/nitr0s/main/panel_transponer.c pruebas/test_transponer.c
	$(CC) $(CFLAGS) -o nitr0transponer esp32/nitr0s/main/panel_transponer.c \
	  pruebas/test_transponer.c
	./nitr0transponer

# Los bytes del chip de reloj, aparte por la misma razón.
bm8563: esp32/nitr0s/main/bm8563.c pruebas/test_bm8563.c
	$(CC) $(CFLAGS) -o nitr0bm8563 esp32/nitr0s/main/bm8563.c pruebas/test_bm8563.c
	./nitr0bm8563

# Las portadas de los libros: de JPEG o PNG a 1 bit.
tapa: esp32/nitr0s/main/tapa.c pruebas/test_tapa.c
	$(CC) $(CFLAGS) -o nitr0tapa esp32/nitr0s/main/tapa.c pruebas/test_tapa.c -lm
	./nitr0tapa

# De .epub a texto, a ficha y a portada.
epub: esp32/nitr0s/main/epub.c esp32/nitr0s/main/tapa.c pruebas/test_epub.c
	$(CC) -std=gnu11 -Wall -Wextra -Werror -O2 -g -Iesp32/cabeceras-de-mentira -o nitr0epub \
		esp32/nitr0s/main/epub.c esp32/nitr0s/main/tapa.c pruebas/test_epub.c -lm
	./nitr0epub

# Fusiona el mismo registro que el servidor y compara el estado. El material lo
# genera el servidor con:
#   NITR0S_FIXTURE=$(PWD)/pruebas/datos go test ../servidor/internal/merge/ -run Fixture
cruzado: $(NUCLEO) pruebas/test_cruzado.c
	$(CC) $(CFLAGS) -o nitr0cruzado nucleo/opfmt.c nucleo/fusion.c pruebas/test_cruzado.c
	./nitr0cruzado pruebas/datos

arbitro: nucleo/arbitro.c nucleo/agenda.c pruebas/test_arbitro.c
	$(CC) $(CFLAGS) -o nitr0arbitro nucleo/arbitro.c nucleo/agenda.c pruebas/test_arbitro.c
	./nitr0arbitro

# El MISMO núcleo compilado a WebAssembly: el aparato dentro del navegador.
# No necesita Emscripten, solo clang, porque el núcleo no toca el sistema
# operativo y la libc que le falta son 200 líneas en wasm/libc.c.
WASM_SRC := $(NUCLEO) $(APPS) wasm/libc.c wasm/aparato.c
#
# Se compila a un TEMPORAL y solo se mueve encima del bueno si salió bien.
# Compilar directamente sobre wasm/aparato.wasm lo dejaba destruido cuando el
# compilador no sabía apuntar a wasm32 —el clang de Apple, por ejemplo—, y
# como ese fichero está versionado para poder desplegar sin compilador, el
# resultado era un despliegue roto en una máquina que no tenía culpa de nada.
wasm:
	clang --target=wasm32 -nostdlib -O2 -Wall -Wextra -Werror -Iwasm/include \
	  -Wl,--no-entry -Wl,--export-memory -Wl,--allow-undefined \
	  -Wl,--initial-memory=4194304 -o wasm/aparato.wasm.nuevo $(WASM_SRC)
	mv wasm/aparato.wasm.nuevo wasm/aparato.wasm
	@echo "wasm/aparato.wasm: $$(wc -c < wasm/aparato.wasm) bytes"

# Lo que el APARATO va a sacar por el puerto serie mientras no haya mapa de
# patas del panel: el mismo volcador, con las pantallas de muestra. Sirve para
# juzgar si se lee ANTES de grabar nada, que si no la primera sesión con el
# aparato se gasta entera en descubrir que no.
#   make consola            todas
#   make consola M=tareas   una
MIRAR := esp32/nitr0s/main/consolapantalla.c esp32/nitr0s/pruebas/mirar.c
consola: $(NUCLEO) sim/muestras.c $(MIRAR)
	$(CC) $(CFLAGS) -o nitr0mirar $(NUCLEO) sim/muestras.c $(MIRAR)
	./nitr0mirar $(M)

# Levanta un servidor de verdad y sincroniza contra él. Necesita Go.
e2e: sim
	./pruebas/e2e.sh

limpiar:
	rm -f nitr0sim nitr0test nitr0cruzado nitr0arbitro nitr0transponer nitr0bm8563 nitr0tapa nitr0epub nitr0mirar *.pbm
