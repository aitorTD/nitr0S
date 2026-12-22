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

// Lo que espera una tecla SOLA que podría ser la primera mitad de una
// combinación, por si llega la segunda. Dos pulgares no caen a la vez: caen
// con unas decenas de milisegundos entre medias. 80 ms es holgado para eso y
// cuesta 50 más que el antirrebote; la alternativa —no responder hasta
// soltar— costaba los 150-200 ms que dura una pulsación, y justo en las dos
// teclas que más se usan.
#define BOTONES_COMBO_MS 80

// A partir de aquí es pulsación larga, y sale N0_ACT_*_LARGO. 600 ms es lo
// que el diseño llama «a propósito» sin llegar a «se me ha quedado pillado».
#define BOTONES_LARGA_MS 600

// Y lo que tardan las SIGUIENTES. Una tecla que repite —bajar por una lista,
// recorrer una fila del teclado— no puede ir al mismo paso que el umbral de
// «esto es una pulsación larga»: a 600 ms, cruzar las diez columnas de la
// rejilla costaba seis segundos. Es la curva de repetición de cualquier
// teclado, y las repeticiones se agrupan antes de llegar a la app, así que
// una ráfaga es un evento con contador y UN repintado.
#define BOTONES_REPETIR_MS 180

// Lo que dura el modo escucha si nadie pulsa. Mientras está armado las teclas
// no hacen lo suyo, así que esto no es un detalle de comodidad: es lo que
// impide que el aparato se quede mudo porque la app que lo pidió se fue.
#define BOTONES_ESCUCHA_MS 10000

// Dos pulsaciones del mismo botón dentro de esta ventana van en un solo evento
// con repeat++. Fuera de ella son dos eventos.
#define BOTONES_AGRUPAR_MS 250

// Lo que hay que mantener el botón de ENCENDIDO para que el aparato se apague.
//
// Es el doble que una pulsación larga normal, y a propósito: apagar no se
// deshace con otra pulsación —hay que volver a mantener para encender— así
// que equivocarse cuesta más que en cualquier otra tecla. 1200 ms es «lo
// estoy haciendo adrede» sin llegar a ser incómodo.
//
// BAJA DE 1200 A 900 el 22-12-2026: el autor informó de que mantener «a veces no
// funciona». Lo gordo eran otros fallos (ver paso_encendido y sueno.c), pero
// 1200 más el segundo y medio de la portada eran casi tres segundos sin señal.
#define BOTONES_APAGAR_MS 900

// Lo que se comprueba al ENCENDER. Es menos porque no empieza a contar con el
// dedo: cuando el programa llega a mirar, el chip lleva ya un rato arrancando
// con el botón pulsado, y ese rato también es mantener.
#define BOTONES_ENCENDER_MS 400

// Las teclas se nombran por su POSICIÓN —n0_tecla_t, en el núcleo— y no por
// lo que hacen. Antes este fichero tenía su propio enumerado con ABAJO,
// ARRIBA, OK y ATRÁS, y eso era justo lo que impedía cambiar qué hace cada
// una: el nombre llevaba la respuesta dentro.

// Abre las patas. Devuelve false si no se pudo, y entonces el aparato NO tiene
// entrada: quien llama tiene que pintarlo, no seguir como si nada.
bool botones_init(void);

// Lo que haya pulsado en el botón de encendido AHORA no cuenta como orden de
// apagar: hay que soltarlo antes. Es el dedo que acaba de encender el aparato.
void botones_encendido_perdonar(void);
void botones_cerrar(void);

// La lectura cruda: un mapa de bits con una posición por botón, 1 = pulsado.
// -1 si las patas no están abiertas. Es lo que enseña el diagnóstico y lo
// primero que hay que mirar cuando una tecla no responde.
int botones_crudo(void);

// El mapa de teclas que está en uso. `botones_fijar_mapa` lo cambia EN
// CALIENTE: la siguiente pulsación ya va por el nuevo. Guardarlo para el
// próximo arranque es cosa de ajustes.c, no de aquí.
void botones_mapa(n0_teclas_t *out);
void botones_fijar_mapa(const n0_teclas_t *m);

// Armar el modo escucha: la próxima pulsación sale como un N0_EV_TECLA con la
// máscara de teclas en `arg`, y las teclas vuelven a hacer lo suyo. Se agota
// solo a los BOTONES_ESCUCHA_MS; no hay forma de desarmarlo y no hace falta.
void botones_escuchar(void);

// Mete en la cola la pulsación que causó este despertar, a partir de la
// máscara de patas de sueno_patas_que_despertaron(). Ver el comentario largo
// en botones.c: sin esto, la tecla con la que enciendes el aparato no llega a
// ninguna app y hay que pulsar dos veces. Pide el mapa de teclas cargado, o
// sea que va DESPUÉS de botones_init().
void botones_encolar_despertar(uint64_t patas);

// Ya no hace nada: el muestreo va en su propio temporizador de 5 ms desde que
// se midió que el bucle, bloqueado 600 ms pintando, se comía las pulsaciones
// cortas. Se deja declarada y vacía para que quien la llame no crea que hace
// falta.
void botones_tic(uint64_t ahora_us);

// Saca el siguiente evento, si lo hay. Devuelve false cuando no queda nada.
bool botones_siguiente(n0_evento_t *ev);
// ¿Hay algo por recoger? Sin recogerlo.
bool botones_en_cola(void);

// ¿Hay algún botón pulsado ahora mismo? Lo pregunta el árbitro antes de
// dormir: dormirse con el dedo encima y despertar por esa misma pulsación es
// un bucle de despertares.
bool botones_alguno_pulsado(void);

// --- El botón de encendido ---------------------------------------------------
//
// VA APARTE DEL MAPA, y no es un descuido. Las otras seis teclas se pueden
// cambiar desde Ajustes; esta no, porque es la única que tiene que seguir
// haciendo lo mismo cuando el aparato está apagado, y entonces no hay mapa
// que leer: lo que hay es una pata armada en el despertar del sueño profundo.
// Una tecla que se puede remapear y que además enciende el aparato sería dos
// cosas distintas con el mismo nombre.
//
// Y HAY QUE DECIR LO QUE NO SE SABE: que el firmware pueda leer GPIO3 NO está
// comprobado en esta unidad. Sale del perfil de FreeInk, no de una medición, y
// puede que el botón vaya solo al hardware de alimentación y el ESP32 no lo
// vea nunca. Si es así, esto no se dispara jamás y no estorba a nada; la
// combinación de apagado del mapa de fábrica es el camino de repuesto.
//
// La medida que lo cierra ya está puesta: botones_vigilar() escribe una línea
// cuando «encendido?» cambia. Pulsar el botón con la consola abierta contesta.

// ¿Se ha mantenido el botón de encendido lo suficiente para apagar? Devuelve
// true UNA vez por pulsación y se rearma al soltar, así que quien lo consulta
// en un bucle no apaga dos veces.
bool botones_apagado_pedido(void);

// ¿Está el botón de encendido pulsado AHORA? Lo pregunta el arranque para
// confirmar que quien despertó al aparato lo mantuvo pulsado de verdad, y no
// que se lo rozó el bolsillo.
bool botones_encendido_pulsado(void);

// ¿Se mantiene pulsado durante `ms` seguidos? Bloquea ese tiempo y devuelve
// false en cuanto se suelte.
//
// Se abre la pata ella sola y NO necesita botones_init: la llama el arranque
// antes de que exista nada más, que es justo donde hay que decidir si este
// encendido iba en serio. Es el mismo patrón que selector_piden_fabrica().
bool botones_encendido_mantenido(uint32_t ms);

// Registra por consola CUÁL de las siete patas de la placa está pulsada, y
// solo cuando cambia. Existe para medir el mapa en ESTE aparato en vez de
// heredarlo: pulsas una tecla, miras la consola, y sabes qué pata es.
void botones_vigilar(void);

#endif
