// contenido — el canal C1 en el aparato: bytes direccionados por su hash.
//
// EL REGISTRO LLEVA EL PUNTERO, NO EL CONTENIDO. Lo que viaja dentro del sobre
// firmado de una sincronización es la entidad del banco: su nombre, su
// categoría y el resumen SHA-256 de sus preguntas. Los bytes de las preguntas
// se piden aparte, a `/v1/content/<hash>`, y es lo que hace esto.
//
// POR QUÉ SEPARADO Y NO DENTRO DEL REGISTRO. El registro se funde: cada
// aparato recibe TODAS las operaciones y las guarda para siempre, porque es lo
// que permite sincronizar sin servidor de por medio. Un banco de preguntas son
// decenas de kilobytes que nunca cambian; meterlos ahí sería hacer crecer para
// siempre la única estructura que no se puede podar, y por un dato que es
// inmutable y que se puede volver a pedir cuando haga falta.
//
// Y POR ESO EL NOMBRE DEL FICHERO EN LA CACHE ES EL HASH. No es una
// abreviatura: es el resumen de lo que hay dentro. Dos bancos con el mismo
// contenido son el mismo fichero, un banco renombrado en la consola no se
// vuelve a bajar, y comprobar que un fichero de la cache no se ha estropeado
// es volver a resumirlo y comparar. Una cache con claves inventadas necesita
// invalidación; esta no, porque no hay forma de que la clave y el valor dejen
// de corresponderse sin que se note.
#ifndef NITR0S_CONTENIDO_H
#define NITR0S_CONTENIDO_H

#include <stdbool.h>
#include <stddef.h>

// Tope de un contenido. El validador del servidor no pone techo al banco
// entero, solo a cada pregunta, así que el techo se pone aquí: 96 KB son unas
// mil preguntas largas, más de las que nadie repasa de una sentada, y caben en
// la PSRAM sin discutir con el montón en el momento de la radio.
#define CONTENIDO_MAX (96 * 1024)

// Prepara la cache si hay tarjeta. Sin tarjeta devuelve false y el aparato
// sigue: lo que vive en la tarjeta tiene que poder faltar, y entonces los
// bancos simplemente no se pueden abrir y la app lo dice.
bool contenido_init(void);

// Deja los bytes de `hash64` a mano y devuelve un puntero a ellos, válido
// HASTA LA LLAMADA SIGUIENTE a cualquier función de este módulo. Pone `*n` al
// tamaño. NULL si no están.
//
// NO BAJA NADA: lee de la cache y ya. Bajar enciende la radio, y encender la
// radio porque alguien ha entrado en una pantalla es justo lo que este
// firmware no hace. Lo que falte se baja en la sincronización siguiente, que
// es cuando la radio ya está encendida de todas formas.
const char *contenido_abrir(const char *hash64, size_t *n);

// Suelta el buffer. Se llama al salir de la app: son 96 KB de PSRAM que no
// tienen por qué seguir reservados mientras se mira el tablero.
void contenido_cerrar(void);

// Baja a la cache los bancos apuntados en el registro que todavía no estén.
// SE LLAMA DESDE DENTRO DEL CICLO DE SINCRONIZACIÓN, con la radio ya
// encendida y el cerrojo del árbitro pedido. Devuelve cuántos bajó.
int contenido_bajar_pendientes(void);

// Por qué falló lo último, para poder decirlo en la pantalla en vez de dejar
// una lista vacía sin explicación. Nunca NULL.
const char *contenido_por_que(void);

#endif
