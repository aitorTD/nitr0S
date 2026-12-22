// pomodoro — el motor del temporizador, sin pantalla y sin reloj propio.
//
// VA POR HORA DE PARED y no por un contador: el aparato duerme entre minuto y
// minuto, y puede apagarse o reiniciarse a mitad de un bloque. Lo único que
// sobrevive a todo eso es saber A QUÉ HORA empezó. El tiempo que queda no se
// guarda en ningún sitio, se calcula.
//
// Nunca pregunta la hora: se la dan. Así se prueba en el ordenador un bloque
// de veinticinco minutos en un microsegundo.
#ifndef NITR0S_POMODORO_H
#define NITR0S_POMODORO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { N0_POMO_CONCENTRACION = 0, N0_POMO_CORTO, N0_POMO_LARGO } n0_pomo_fase_t;
typedef enum { N0_POMO_LISTO = 0, N0_POMO_CORRIENDO, N0_POMO_PAUSA } n0_pomo_estado_t;

// Lo que se puede cambiar. El orden es el de la pantalla de ajustes.
typedef enum {
    N0_POMO_AJ_CONCENTRACION = 0,  // minutos
    N0_POMO_AJ_CORTO,
    N0_POMO_AJ_LARGO,
    N0_POMO_AJ_BLOQUES,   // bloques antes del descanso largo
    N0_POMO_AJ_OBJETIVO,  // bloques al día; 0 es sin objetivo
    N0_POMO_AJ_AVISO,     // cuántas veces se repite la animación del final
    N0_POMO_AJ__N,
} n0_pomo_ajuste_t;

// Cuánto se sigue contando después de cumplirse el tiempo. Si nadie pulsa en una
// hora es que no hay nadie: sin tope, dejarlo olvidado una noche apuntaría ocho
// horas de concentración y se comería la batería.
#define N0_POMO_DE_MAS_S 3600

typedef struct {
    uint32_t conc_s, desc_s;
    uint16_t dia;      // días desde 1970, hora local. En un mes, su día 1. 0 es hueco libre
    uint16_t bloques;  // de concentración, terminados
} n0_pomo_suma_t;

// Para la semana y el mes en curso hacen falta 37 días; de lo anterior queda la
// suma por meses y el total, que no se borra nunca.
#define N0_POMO_DIAS 40
#define N0_POMO_MESES 12

// LO QUE SE GUARDA, tal cual y de una vez: el estado y las cuentas van juntos para
// que un apagón no pueda apuntar un bloque dos veces ni perderlo.
typedef struct {
    uint8_t version, fase, estado;
    uint8_t bloque;  // bloques de concentración terminados en este ciclo
    uint8_t aj[N0_POMO_AJ__N];
    uint8_t relleno[2];
    uint32_t plan_s;   // lo que iba a durar, fijado al empezar
    uint32_t hecho_s;  // lo acumulado antes de la última pausa
    int64_t desde_s;   // desde cuándo corre el tramo de ahora
    int64_t empezo_s;  // cuándo empezó: a ese día se apunta
    n0_pomo_suma_t total;
    n0_pomo_suma_t dias[N0_POMO_DIAS];
    n0_pomo_suma_t meses[N0_POMO_MESES];
} n0_pomo_datos_t;

typedef struct {
    n0_pomo_datos_t d;
    bool sucio;    // hay algo que guardar
    bool avisado;  // el final de este tramo ya se ha anunciado
} n0_pomo_t;

// Lo que hay que enseñar en un instante.
typedef struct {
    n0_pomo_fase_t fase;
    n0_pomo_estado_t estado;
    bool terminado;     // se ha cumplido el tiempo y sigue contando
    int16_t minutos;    // los que quedan, o los que van de más si terminó
    int16_t queda_mil;  // de 0 a 1000, para el dibujo
    int16_t bloque, bloques;
    int32_t queda_s;
    int32_t cambia_en_s;  // cuándo dejará de valer esto; -1 si no va a cambiar
} n0_pomo_foto_t;

void n0_pomo_init(n0_pomo_t *p);

// Recupera lo guardado. Si no cuadra devuelve false y deja los valores de fábrica.
// Un tramo que se cumplió con el aparato apagado se cierra con su duración prevista:
// nadie estuvo concentrado mientras no había nada encendido.
bool n0_pomo_cargar(n0_pomo_t *p, const void *b, size_t n, int64_t ahora, int32_t desfase);

void n0_pomo_foto(const n0_pomo_t *p, int64_t ahora, n0_pomo_foto_t *f);
// ¿Hay algo contando? Mientras lo haya, el aparato no puede pasar al sueño profundo.
bool n0_pomo_contando(const n0_pomo_t *p, int64_t ahora);

// El botón: empezar, pausar, seguir; y si el tiempo se cumplió, pasar a lo siguiente.
void n0_pomo_pulsar(n0_pomo_t *p, int64_t ahora, int32_t desfase);
// Cierra el tramo, apunta lo que haya durado y prepara el siguiente, sin empezarlo.
void n0_pomo_terminar(n0_pomo_t *p, int64_t ahora, int32_t desfase);
// Vuelve al principio del mismo tramo. Lo que llevabas se apunta igual.
void n0_pomo_reiniciar(n0_pomo_t *p, int64_t ahora, int32_t desfase);
void n0_pomo_ciclo_nuevo(n0_pomo_t *p, int64_t ahora, int32_t desfase);
// Un ciclo a medias de otro día no se retoma: se empieza por el bloque uno.
void n0_pomo_al_dia(n0_pomo_t *p, int64_t ahora, int32_t desfase);
// Al apagar: lo que corre se pausa, y lo que ya se había cumplido se cierra.
void n0_pomo_al_apagar(n0_pomo_t *p, int64_t ahora, int32_t desfase);

void n0_pomo_ajustar(n0_pomo_t *p, n0_pomo_ajuste_t a, int delta);
int n0_pomo_repeticiones(const n0_pomo_t *p);

int32_t n0_pomo_dia_de(int64_t s, int32_t desfase);
int32_t n0_pomo_mes_de(int32_t dia);  // el día 1 de su mes
n0_pomo_suma_t n0_pomo_un_dia(const n0_pomo_t *p, int32_t dia);
n0_pomo_suma_t n0_pomo_un_mes(const n0_pomo_t *p, int32_t primero);
n0_pomo_suma_t n0_pomo_entre(const n0_pomo_t *p, int32_t desde, int32_t hasta);

// Días seguidos con algo terminado, hasta hoy. Si hoy aún no hay nada, hasta ayer: la
// racha no se pierde por mirarla por la mañana. Como mucho, los días que se guardan.
int n0_pomo_racha(const n0_pomo_t *p, int32_t hoy);

// El único que hay. Vive en el núcleo y no en la app porque sigue contando con la
// app cerrada.
n0_pomo_t *n0_pomo(void);

#endif
