// diario — lo que se hace cada día con el aparato, contado. De aquí salen las estadísticas.
//
// Las cuentas de los últimos días van aquí, enteras, y la plataforma las guarda de una vez,
// como las del Pomodoro. Al registro pasan POR MESES y solo cuando hay red (`publicar`): cada
// cambio es una operación con el mes entero, y con una por página leída una semana sin wifi
// llenaría el registro.
//
// Lo que se publica es el valor del día y no lo que ha crecido, así que repetirlo no suma dos
// veces. Y para mirar atrás se junta lo del registro con lo de aquí: si esto se pierde, lo
// publicado vuelve de la Pi.
#ifndef NITR0S_DIARIO_H
#define NITR0S_DIARIO_H

#include "app.h"
#include "pomodoro.h"

// El orden es el del registro, y lo lee servidor/internal/diario: lo nuevo, al final.
typedef enum {
    N0_DIARIO_LECTURA_S = 0,
    N0_DIARIO_PAGINAS,
    N0_DIARIO_ENFOQUE_S,
    N0_DIARIO_SESIONES,
    N0_DIARIO_PREGUNTAS,
    N0_DIARIO_ACIERTOS,
    N0_DIARIO_TARJETAS,
    N0_DIARIO_RECORDATORIOS,
    N0_DIARIO_NOTICIAS,
    N0_DIARIO_COMPRA,
    N0_DIARIO__N,
    N0_DIARIO_LIBROS = N0_DIARIO__N,  // este no se cuenta: sale de la lista de terminados
} n0_diario_que_t;

#define N0_DIARIO_DIAS 32
#define N0_DIARIO_LIBROS_MAX 6

typedef struct {
    uint16_t dia;  // desde 1970, en hora de aquí. 0 es hueco libre
    uint16_t v[N0_DIARIO__N];
} n0_diario_fila_t;

typedef struct {
    uint16_t dia;
    char titulo[N0_LIBRO_TITULO];
} n0_terminado_t;

// LO QUE SE GUARDA, tal cual.
typedef struct {
    uint8_t version, n_libros, relleno[2];
    uint32_t falta;  // un bit por fila: tiene algo que el registro no sabe
    n0_diario_fila_t filas[N0_DIARIO_DIAS];
    n0_terminado_t libros[N0_DIARIO_LIBROS_MAX];  // los que el registro no sabe
} n0_diario_datos_t;

typedef struct {
    n0_diario_datos_t d;
    bool sucio;  // hay algo que guardar
} n0_diario_t;

// El único que hay.
n0_diario_t *n0_diario(void);

// Recupera lo guardado. Si no cuadra devuelve false y empieza de cero, con lo que el Pomodoro
// ya tenía apuntado si se le da.
bool n0_diario_cargar(const void *b, size_t n, const n0_pomo_t *pomo);

// Suma a hoy. Sin hora de fiar no se apunta: no se sabría a qué día. Con `n` negativo quita,
// que es lo que hace desmarcar algo, y de cero no baja.
void n0_diario_sumar(n0_diario_que_t que, int32_t n);
void n0_diario_sumar_en(int32_t dia, n0_diario_que_t que, int32_t n);
// Se ha llegado al final de un libro. Volver a pasar por la última página no cuenta otra vez.
void n0_diario_terminado(const char *titulo);

// Pasa al registro lo que falte. Verdadero si había algo.
bool n0_diario_publicar(void);

// Hoy, en días desde 1970, o 0 si no hay hora de fiar.
int32_t n0_diario_hoy(void);
// Lo de `n` días seguidos desde `desde`.
void n0_diario_serie(n0_diario_que_t que, int32_t desde, int n, uint32_t *out);
// Un mes entero, por su número (n0_mes_de), y todo lo que hay.
uint32_t n0_diario_mes(n0_diario_que_t que, int32_t mes);
uint32_t n0_diario_total(n0_diario_que_t que);
// Días seguidos con algo, hasta hoy; si hoy aún no hay nada, hasta ayer.
int n0_diario_racha(n0_diario_que_t que);
// Los libros terminados, el último el primero, saltándose `desde`. Devuelve cuántos ha puesto.
int n0_diario_terminados(int desde, n0_terminado_t *out, int max);

#endif
