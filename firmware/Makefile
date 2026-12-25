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
           nucleo/fuente_reloj.c nucleo/fuente_pila.c nucleo/fuente_mes.c nucleo/fuente_mes_titulo.c nucleo/fuente_temas.c nucleo/cielo.c \
           nucleo/fuente_fuerte.c nucleo/fuente_lectura.c nucleo/lectura.c \
           nucleo/iconos.c nucleo/teclas.c nucleo/portada.c nucleo/teclado.c nucleo/elegir.c nucleo/palabras.c nucleo/palabras_datos.c \
           nucleo/banco.c nucleo/edicion.c nucleo/clima.c nucleo/horario.c nucleo/repetir.c nucleo/calendario.c nucleo/alarma.c nucleo/trozos.c nucleo/pomodoro.c nucleo/diario.c \
           nucleo/fuente_contador.c nucleo/fuente_propuesta.c nucleo/logo.c nucleo/mar.c nucleo/fuente_mar.c \
           nucleo/surcos.c nucleo/patio.c nucleo/fuente_alhambra.c \
           nucleo/menhir.c nucleo/fuente_menhir.c nucleo/aviso.c nucleo/fuente_aviso.c
APPS    := apps/listas.c apps/tareas.c apps/tests.c apps/noticias.c apps/clima.c apps/pomodoro.c apps/estadisticas.c apps/estado.c \
           apps/horario.c apps/calendario.c apps/libros.c apps/estudio.c apps/tarjetas.c apps/notas.c apps/tienda.c apps/cambios.c apps/capturas.c apps/registro.c apps/completar.c
SIM     := sim/main.c sim/muestras.c sim/pbm.c sim/guion.c sim/almacen_falso.c \
           sim/transporte.c sim/sincronizar.c sim/completo.c sim/catalogo.c
PRUEBAS := pruebas/test_nucleo.c sim/muestras.c

.PHONY: todo catalogo botones sim pruebas cruzado arbitro transponer e2e consola limpiar bm8563 tapa epub librospi
todo: sim pruebas botones arbitro transponer bm8563 tapa epub cruzado catalogo

sim: $(NUCLEO) $(APPS) $(SIM)
	$(CC) $(CFLAGS) -o nitr0sim $(NUCLEO) $(APPS) $(SIM)

# Que las fichas y los temas que enseña el panel son los de este firmware, y que están las notas
# de esta versión.
catalogo: sim
	python3 ../herramientas/catalogo.py --mirar
	python3 ../herramientas/cambios.py --mirar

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

# De la pata a la acción: antirrebote, largas, combinaciones y teclear deprisa.
botones: esp32/nitr0s/main/botones.c pruebas/test_botones.c nucleo/teclas.c
	$(CC) -std=gnu11 -Wall -Wextra -Werror -O2 -g -Iesp32/cabeceras-de-mentira -Iesp32/nitr0s/main -o nitr0botones \
		pruebas/test_botones.c nucleo/teclas.c
	./nitr0botones

# De .epub a texto, a ficha y a portada.
epub: esp32/nitr0s/main/epub.c esp32/nitr0s/main/tapa.c pruebas/test_epub.c
	$(CC) -std=gnu11 -Wall -Wextra -Werror -O2 -g -Iesp32/cabeceras-de-mentira -o nitr0epub \
		esp32/nitr0s/main/epub.c esp32/nitr0s/main/tapa.c pruebas/test_epub.c -lm
	./nitr0epub

# Los libros del panel, a la tarjeta: aquí es una carpeta.
LIBROSPI := $(addprefix esp32/nitr0s/main/,librospi.c libroteca.c epub.c tapa.c) pruebas/test_librospi.c
librospi: $(NUCLEO) $(LIBROSPI)
	$(CC) -std=gnu11 -Wall -Wextra -Werror -O2 -g -Iesp32/cabeceras-de-mentira -DTARJETA_RAIZ='"tarjeta-de-prueba"' \
		-o nitr0librospi $(NUCLEO) $(LIBROSPI) -lm
	./nitr0librospi
	rm -rf tarjeta-de-prueba

# Fusiona el mismo registro que el servidor y compara el estado. El material lo
# genera el servidor con:
#   NITR0S_FIXTURE=$(PWD)/pruebas/datos go test ../servidor/internal/merge/ -run Fixture
cruzado: $(NUCLEO) pruebas/test_cruzado.c
	$(CC) $(CFLAGS) -o nitr0cruzado nucleo/opfmt.c nucleo/fusion.c pruebas/test_cruzado.c
	./nitr0cruzado pruebas/datos

arbitro: nucleo/arbitro.c nucleo/agenda.c pruebas/test_arbitro.c
	$(CC) $(CFLAGS) -o nitr0arbitro nucleo/arbitro.c nucleo/agenda.c pruebas/test_arbitro.c
	./nitr0arbitro

# Lo que el aparato saca por el puerto serie cuando el panel no contesta: el mismo
# volcador, con las pantallas de muestra.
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
	rm -f nitr0sim nitr0test nitr0cruzado nitr0arbitro nitr0transponer nitr0bm8563 nitr0tapa nitr0epub nitr0librospi nitr0botones nitr0mirar *.pbm
