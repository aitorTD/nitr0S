// botones — las teclas del aparato, cada una en su pata.
//
// OJO SI VIENES DE UNA VERSIÓN VIEJA DE ESTE FICHERO: aquí ponía que los
// cuatro botones colgaban de GPIO5 por una escalera de resistencias y se leían
// por ADC. ES FALSO y está refutado en el dossier (F-05 y F-29, tachados). Son
// siete entradas DIGITALES sueltas, activas a nivel bajo con resistencia de
// subida. El mapa, qué está comprobado y qué no, en
// diseno/botones-del-aparato.md.
//
// Lo que sale de aquí son eventos del núcleo, ya con antirrebote, con
// pulsación larga y con las repeticiones AGRUPADAS. Agrupar y no descartar es
// deliberado: la tinta electrónica tarda cientos de milisegundos en refrescar,
// y en ese rato caben cuatro pulsaciones de «abajo». Descartarlas hace que el
// aparato parezca roto; agruparlas hace que baje cuatro filas de una vez, que
// es lo que la persona pidió.
#ifndef NITR0S_BOTONES_H
#define NITR0S_BOTONES_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/app.h"

// Antirrebote. Por debajo de esto una lectura no cuenta como cambio.
#define BOTONES_ANTIRREBOTE_MS 30

// A partir de aquí es pulsación larga, y sale N0_ACT_*_LARGO. 600 ms es lo
// que el diseño llama «a propósito» sin llegar a «se me ha quedado pillado».
#define BOTONES_LARGA_MS 600

// Dos pulsaciones del mismo botón dentro de esta ventana van en un solo evento
// con repeat++. Fuera de ella son dos eventos.
#define BOTONES_AGRUPAR_MS 250

typedef enum {
    BOTON_NINGUNO = -1,
    BOTON_ABAJO = 0,
    BOTON_ARRIBA,
    BOTON_OK,
    BOTON_ATRAS,
    BOTON__MAX,
} boton_t;

const char *boton_str(boton_t b);

// Abre las patas. Devuelve false si no se pudo, y entonces el aparato NO tiene
// entrada: quien llama tiene que pintarlo, no seguir como si nada.
bool botones_init(void);
void botones_cerrar(void);

// La lectura cruda: un mapa de bits con una posición por botón, 1 = pulsado.
// -1 si las patas no están abiertas. Es lo que enseña el diagnóstico y lo
// primero que hay que mirar cuando una tecla no responde.
int botones_crudo(void);

// Qué botón corresponde a una lectura cruda. Con varios pulsados a la vez gana
// el primero de la tabla.
boton_t botones_clasificar(int crudo);

// Ya no hace nada: el muestreo va en su propio temporizador de 5 ms desde que
// se midió que el bucle, bloqueado 600 ms pintando, se comía las pulsaciones
// cortas. Se deja declarada y vacía para que quien la llame no crea que hace
// falta.
void botones_tic(uint64_t ahora_us);

// Saca el siguiente evento, si lo hay. Devuelve false cuando no queda nada.
bool botones_siguiente(n0_evento_t *ev);

// ¿Hay algún botón pulsado ahora mismo? Lo pregunta el árbitro antes de
// dormir: dormirse con el dedo encima y despertar por esa misma pulsación es
// un bucle de despertares.
bool botones_alguno_pulsado(void);

// Registra por consola CUÁL de las siete patas de la placa está pulsada, y
// solo cuando cambia. Existe para medir el mapa en ESTE aparato en vez de
// heredarlo: pulsas una tecla, miras la consola, y sabes qué pata es.
void botones_vigilar(void);

#endif
