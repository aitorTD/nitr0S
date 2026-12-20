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

// Techo por despertar. Pasado esto se DUERME A LA FUERZA, pase lo que pase, y
// se anota a quién había que culpar. Es una cifra de diseño, no una medida.
#define N0_TECHO_DESPERTAR_MS 15000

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
    uint64_t despierto_desde_us;
    n0_causa_t causa_actual;
    uint32_t techo_ms;
    n0_contabilidad_t *cont;  // en memoria RTC
    uint64_t (*ahora_us)(void);
    int bateria_pct;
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

// ¿Se puede sincronizar? Por debajo del suelo de batería, no: hay que reservar
// para pintar una pantalla y dormir.
bool n0_arbitro_puede_sincronizar(const n0_arbitro_t *a);
void n0_arbitro_sinc_resultado(n0_arbitro_t *a, bool ok);
uint32_t n0_arbitro_espera_ms(const n0_arbitro_t *a);

#endif
