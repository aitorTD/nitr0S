// arbitro — el único componente autorizado a dormir.
//
// Sostiene el invariante que manda sobre todos los demás del proyecto:
// SIEMPRE SE VUELVE A DORMIR, con todos los raíles apagados y los reintentos
// acotados. Nada más en el sistema llama a dormir; todo lo demás PIDE estar
// despierto, con nombre y con caducidad.
//
// Un cerrojo sin caducidad es un aparato que no duerme, y «el aparato se quedó
// sin batería porque nunca durmió» es el modo de fallo que el brief señala
// como más probable. Por eso aquí no hay forma de pedir un cerrojo eterno.
#ifndef NITR0S_ARBITRO_H
#define NITR0S_ARBITRO_H

#include <stdbool.h>
#include <stdint.h>

#define N0_MAX_CERROJOS 8
#define N0_NOMBRE_DUENO 16

// Techo de INACTIVIDAD. Pasado esto sin que nadie toque una tecla se DUERME A
// LA FUERZA, pase lo que pase, y se anota a quién había que culpar.
//
// EL 20-12-2026 ESTO ERA UN TECHO DESDE EL DESPERTAR, Y HACÍA EL APARATO
// INUTILIZABLE. Quince segundos desde que se enciende la pantalla, pulsaras lo
// que pulsaras: con un refresco de 602 ms medidos, son unas veinticinco
// pulsaciones, y escribir «leche» en el teclado de la pantalla son muchas más.
// A mitad de palabra el árbitro dormía el aparato, el lanzador desenrollaba la
// pila de apps y el sueño profundo se llevaba la RAM: volvías a la pantalla de
// inicio con el borrador borrado. El informe decía «cuando añado un ítem no se
// guarda» y «vuelve a la pantalla principal y borra el progreso».
//
// El techo existe para cazar a QUIEN SE QUEDÓ UN CERROJO, no a quien está
// usando el aparato. Una persona pulsando botones no es una fuga; es la razón
// de ser de la pantalla. Así que el reloj de este techo se reinicia con cada
// pulsación de verdad (n0_arbitro_actividad), y lo que acota el caso malo —una
// tecla atascada en un bolso— es el techo ABSOLUTO de abajo, que no se
// reinicia con nada.
#define N0_TECHO_DESPERTAR_MS 15000

// Techo ABSOLUTO por despertar. Este no lo reinicia nada: es el que mantiene
// cierto el invariante de que siempre se vuelve a dormir.
//
// Cinco minutos. Es lo que cuesta escribir unos cuantos ítems con un refresco
// de medio segundo, y es un caso malo asumible: una tecla atascada cuesta
// cinco minutos de vigilia, no un día. El presupuesto de despertares por
// movimiento acota aparte las veces que puede repetirse.
#define N0_TECHO_ABSOLUTO_MS (5u * 60u * 1000u)

// Presupuesto de despertares por movimiento en una ventana. El IMU puede
// dispararse en un bolsillo todo el día; sin tope, la batería se va en eso.
#define N0_MOVIMIENTO_MAX 12
#define N0_MOVIMIENTO_VENTANA_MS (60u * 60u * 1000u)

// Al quinto fallo seguido de sincronización, espera creciente en vez de otro
// reintento. Es el presupuesto de reintentos del documento de sincronización.
#define N0_FALLOS_ANTES_DE_ESPERA 5

typedef enum {
    N0_DESPERTAR_ARRANQUE = 0,
    N0_DESPERTAR_BOTON,
    N0_DESPERTAR_TEMPORIZADOR,
    N0_DESPERTAR_MOVIMIENTO,
    N0_DESPERTAR_CARGA,
    N0_DESPERTAR_FALLO,  // reinicio no explicado: tiene que quedar registrado
    N0_DESPERTAR__MAX,
} n0_causa_t;

const char *n0_causa_str(n0_causa_t c);

typedef enum {
    N0_ENERGIA_ACTIVO = 0,
    N0_ENERGIA_LIGERO,
    N0_ENERGIA_PROFUNDO,
} n0_energia_t;

typedef enum {
    N0_SEGUIR = 0,        // hay trabajo con cerrojo vivo: seguir despierto
    N0_DORMIR_LIGERO,     // nada que hacer pero se espera algo pronto
    N0_DORMIR_PROFUNDO,   // nada que hacer
    N0_DORMIR_A_LA_FUERZA,  // se pasó del techo: se duerme igual
} n0_decision_t;

const char *n0_decision_str(n0_decision_t d);

typedef struct {
    char dueno[N0_NOMBRE_DUENO];  // CON NOMBRE: sin él no se puede atribuir
    uint64_t pedido_us;
    uint64_t caduca_us;
    bool usado;
} n0_cerrojo_t;

// Contabilidad por despertar. Vive en memoria RTC, que sobrevive al deep
// sleep: es lo que permite exigir que el 100% de los reinicios tenga causa.
typedef struct {
    uint32_t despertares[N0_DESPERTAR__MAX];
    uint32_t ms_despierto_total;
    uint32_t ms_despierto_peor;
    uint32_t suenos_forzados;
    uint32_t veces_sobre_techo;
    char ultimo_culpable[N0_NOMBRE_DUENO];
    uint32_t movimiento_en_ventana;
    uint64_t ventana_desde_us;
    uint32_t fallos_sinc_seguidos;
    // Segundos Unix de la última sincronización buena, 0 si ninguna. Vive aquí
    // y no en la RAM del programa porque tiene que sobrevivir al sueño: el
    // aparato se duerme a los pocos segundos y, si esto se perdiera, el
    // tablero diría «sin sincronizar» cada vez que se enciende aunque acabe de
    // ponerse al día. En NVS tampoco: sería una escritura de flash por ciclo
    // para un dato que no importa después de un corte de corriente, que es
    // justo cuando la hora de pared también deja de ser fiable.
    int64_t ultima_sinc_s;
} n0_contabilidad_t;

typedef struct {
    n0_energia_t estado;
    n0_cerrojo_t cerrojos[N0_MAX_CERROJOS];
    // Dos relojes, y la diferencia importa. `despierto_desde_us` es desde la
    // última señal de vida y lo reinicia n0_arbitro_actividad; `vigilia_us` es
    // desde el despertar y no lo reinicia nada. El primero decide cuándo
    // dormir; el segundo es el tope que no se negocia. La contabilidad de
    // batería usa el segundo: el primero mentiría sobre lo que se gastó.
    uint64_t despierto_desde_us;
    uint64_t vigilia_us;
    bool sin_interrumpir;
    n0_causa_t causa_actual;
    uint32_t techo_ms;
    uint32_t techo_absoluto_ms;
    n0_contabilidad_t *cont;  // en memoria RTC
    uint64_t (*ahora_us)(void);
    int bateria_pct;
    bool cargando;
    // Quién dejó caducar un cerrojo en este despertar. Soltar un cerrojo es
    // buen comportamiento; dejarlo caducar es que alguien no lo devolvió, y es
    // justo a quien hay que culpar de un sueño forzado aunque para entonces el
    // cerrojo ya no esté vivo.
    char ultimo_caducado[N0_NOMBRE_DUENO];
} n0_arbitro_t;

void n0_arbitro_init(n0_arbitro_t *a, n0_contabilidad_t *cont, uint64_t (*ahora_us)(void));

// Empieza un despertar. Devuelve false si esta causa está racionada y hay que
// volver a dormir inmediatamente sin hacer nada.
bool n0_arbitro_despertar(n0_arbitro_t *a, n0_causa_t causa);

// SEÑAL DE VIDA: alguien ha pulsado una tecla. Reinicia el reloj del techo de
// inactividad, nunca el absoluto.
//
// Solo la llama la entrada DE VERDAD. Que la llame el propio firmware por su
// trabajo interno —pintar, sincronizar, un temporizador— convertiría el techo
// en un cerrojo eterno con otro nombre, que es exactamente lo que este fichero
// existe para que no pase.
void n0_arbitro_actividad(n0_arbitro_t *a);

// HAY ALGO A MEDIAS QUE NO SE PUEDE INTERRUMPIR. Mientras esté puesto, el techo
// de INACTIVIDAD no se cumple; el ABSOLUTO sí, siempre.
//
// Esto no es un cerrojo con otro nombre, y la diferencia es la que importa: un
// cerrojo dice «tengo trabajo que hacer» y el techo de inactividad lo tumba a
// los quince segundos, porque un cerrojo olvidado es indistinguible de uno
// vivo. Esto dice otra cosa: «si duermes ahora, se PIERDE algo que la persona
// ya ha hecho».
//
// Quien lo pone tiene una obligación, y es la que lo hace seguro: QUITARLO. Se
// pone y se quita desde lo que se ve en pantalla, no desde una decisión que
// alguien pueda olvidarse de deshacer. En el firmware es «hay un campo de texto
// abierto», recalculado en cada pintado: si deja de haberlo, deja de estar.
//
// El caso que lo pide: escribir la contraseña de una red wifi. Son veinte
// caracteres cazados de uno en uno en un teclado de pantalla, con un refresco
// de 602 ms, y pararse a buscar la siguiente letra pasa de diez segundos sin
// esfuerzo. Dormir ahí no ahorra batería: tira el trabajo y obliga a repetirlo
// entero, que es más pantalla y más radio que haberse quedado despierto.
void n0_arbitro_sin_interrumpir(n0_arbitro_t *a, bool si);

// Pide estar despierto. `ms` es obligatorio y se acota al techo: no existe el
// cerrojo eterno. Devuelve el índice, o -1 si no hay sitio.
int n0_cerrojo_pedir(n0_arbitro_t *a, const char *dueno, uint32_t ms);
void n0_cerrojo_soltar(n0_arbitro_t *a, int h);

// Suelta TODOS los cerrojos de un dueño. Es lo que hace el lanzador al
// abandonar una app: los cerrojos pedidos en su nombre son del SISTEMA.
void n0_cerrojos_soltar_de(n0_arbitro_t *a, const char *dueno);
int n0_cerrojos_vivos(n0_arbitro_t *a);

// Qué toca hacer ahora.
n0_decision_t n0_arbitro_evaluar(n0_arbitro_t *a);

// Ejecuta la decisión y cierra la contabilidad del despertar.
void n0_arbitro_dormir(n0_arbitro_t *a, n0_decision_t d);

// ¿Da la batería para encender la radio? Cuántas veces se intenta lo decide la agenda. Hubo
// aquí una racha: al quinto fallo se dejaba de sincronizar, y como solo la borraba un
// acierto, los dos botones se quedaban sin efecto hasta gastar la batería.
bool n0_arbitro_bateria_da(const n0_arbitro_t *a);
void n0_arbitro_sinc_resultado(n0_arbitro_t *a, bool ok);

#endif
