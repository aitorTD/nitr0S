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
NUCLEO  := $(sort $(wildcard nucleo/*.c))
APPS    := $(sort $(wildcard apps/*.c))
SIM     := sim/main.c sim/muestras.c sim/pbm.c sim/guion.c sim/almacen_falso.c \
           sim/transporte.c sim/sincronizar.c sim/completo.c sim/catalogo.c
PRUEBAS := pruebas/test_nucleo.c sim/muestras.c

.PHONY: todo catalogo botones sim pruebas cruzado arbitro transponer e2e consola limpiar bm8563 tapa epub librospi repasos
todo: sim pruebas botones arbitro transponer bm8563 tapa epub librospi repasos cruzado catalogo

sim: $(NUCLEO) $(APPS) $(SIM)
	$(CC) $(CFLAGS) -o nitr0sim $(NUCLEO) $(APPS) $(SIM)

# Que las fichas y los temas que enseña el panel son los de este firmware, que están las notas de
# esta versión, y que lo comprimido es lo que hay en crudo/.
catalogo: sim
	python3 ../herramientas/prensa.py --mirar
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

# El registro de respuestas de la tarjeta: que vuelva entero de la Pi. Lo que va contando se queda
# en registro-de-prueba.txt, y ahí se miran los FALLO.
REPASOS_SD := esp32/nitr0s/main/repasos_sd.c pruebas/test_repasos_sd.c
repasos: $(NUCLEO) $(REPASOS_SD)
	$(CC) -std=gnu11 -Wall -Wextra -Werror -O2 -g -Iesp32/cabeceras-de-mentira -DTARJETA_RAIZ='"registro-de-prueba"' \
		-o nitr0repasos $(NUCLEO) $(REPASOS_SD) -lm
	./nitr0repasos || { grep FALLO registro-de-prueba.txt | head -20; exit 1; }
	rm -rf registro-de-prueba registro-de-prueba.txt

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
	rm -f nitr0sim nitr0test nitr0cruzado nitr0arbitro nitr0transponer nitr0bm8563 nitr0tapa nitr0epub nitr0librospi nitr0repasos nitr0botones nitr0mirar *.pbm
