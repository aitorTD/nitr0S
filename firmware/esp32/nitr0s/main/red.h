// red — el wifi y el transporte HTTP, encendidos SOLO cuando alguien los pide.
//
// La radio es, con diferencia, lo que más gasta de este aparato. Por eso aquí
// no hay un «conectar al arrancar»: se enciende para un ciclo de
// sincronización y se apaga al acabarlo, siempre con un cerrojo con nombre del
// árbitro por encima. Un wifi conectado a la espera de que haga falta es la
// forma más rápida de quedarse sin batería con el aparato quieto.
//
// El transporte es la costura que `sinc` ya tenía prevista: en el simulador
// son sockets, en el navegador es fetch, y aquí es esp_http_client. Ni el
// formato del sobre ni el HMAC saben cuál es, y por eso siguen estando solo en
// C y probados cruzados contra el servidor.
#ifndef NITR0S_RED_H
#define NITR0S_RED_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/app.h"
#include "../../../nucleo/sinc.h"

// Cuánto se espera a tener IP antes de rendirse. Más que esto y el aparato
// está despierto gastando para nada; el árbitro ya contará el fallo y espaciará
// el reintento siguiente.
#define RED_ESPERA_MS 12000

// Tope de la respuesta del servidor en un ciclo. Es también el tope de lo que
// se puede bajar de una vez: si el servidor tuviera más, lo manda en el ciclo
// siguiente, que para eso hay marcas de agua.
#define RED_MAX_RESPUESTA (16 * 1024)

bool red_init(void);

// Enciende la radio y espera IP. Devuelve false si no la hubo.
//
// Mira qué redes hay en el aire y entra en la primera que conozca. Si no hay ninguna, se
// sabe en dos o tres segundos y no en doce.
bool red_encender(void);

// ¿Había alguna conocida a la vista la última vez? «No estoy en casa» no es un fallo.
bool red_habia(void);

// Quien pueda tener prisa: mientras se espera a la red se le pregunta, y con un sí se deja.
void red_cortar_si(bool (*prisa)(void));

// Apaga la radio del todo. Se llama SIEMPRE que se terminó, también cuando
// falló: dejarla encendida tras un fallo es el caso que más batería se come.
void red_apagar(void);

// Milisegundos con la radio encendida desde que hubo corriente.
uint32_t red_ms_total(void);

bool red_conectada(void);

// ¿Se está hablando con la Pi directamente, dentro de la red de casa?
bool red_por_casa(void);

// El transporte para n0_sinc_ciclo(). La URL base sale de los ajustes (NVS).
const n0_transporte_t *red_transporte(void);

// Un GET pelado contra el mismo servidor, para el canal de contenido. `ruta`
// cuelga de la URL base igual que en el POST. Devuelve 0 si la petición se
// pudo hacer —mire luego quien llama el `http`, que un 404 es una petición que
// se hizo bien— y -1 si no hubo ni conexión.
//
// No firma nada, porque el contenido va direccionado por hash y el hash es la
// garantía. Ver el comentario largo de red_bajar() en red.c.
int red_bajar(const char *ruta, uint8_t *resp, size_t cap, size_t *n_resp, int *http);

// Lo mismo sin tenerlo entero en memoria: se va entregando a `f`, que lo corta devolviendo
// false. Empieza en el byte `desde`. 0 solo si llegó hasta el final.
int red_bajar_flujo(const char *ruta, uint32_t desde, bool (*f)(void *, const uint8_t *, size_t),
                    void *ctx, int *http);

// --- Elegir la red desde el aparato -----------------------------------------
//
// Hasta ahora la red de casa solo se podía poner por la consola USB, con el
// aparato enchufado a un ordenador y con el ESP-IDF cargado. Llevárselo a otro
// sitio —a casa de alguien, a la biblioteca— significaba llevarse el portátil
// y el cable. Esto es lo que hace falta para que se pueda hacer con los seis
// botones.
//
// Cuántas redes se devuelven como mucho. Diez: la pantalla enseña diez y
// guardar las treinta que se oyen en un bloque de pisos para tirar veinte
// serían dos kilobytes de RAM en el momento más caro del firmware.
#define RED_MAX_HALLADAS 10

// Mira quién hay. BLOQUEA unos segundos y enciende la radio si estaba
// apagada, y la vuelve a dejar como estaba. Devuelve cuántas redes quedaron, o
// -1 si no se pudo ni mirar.
//
// Deduplica por nombre y ordena por lo bien que se oyen: un repetidor con el
// mismo SSID son dos entradas en el aire y una sola red para quien mira.
int red_explorar(void);
int red_halladas(void);
bool red_hallada(int i, n0_wifi_red_t *out);

// Entra en una red y, si entra, la APUNTA en la NVS y apaga la radio. `clave`
// vacía es una red abierta.
//
// La contraseña no se registra, ni entera ni truncada, ni siquiera su
// longitud: un log con una contraseña dentro acaba pegado en un informe.
bool red_conectar_a(const char *ssid, const char *clave);

#endif
