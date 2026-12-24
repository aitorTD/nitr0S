// trozos — un trozo de cada app, para mirarlo sin abrirla: los de la pantalla de inicio y
// los de la de apagado son los mismos.
//
// Salen del almacén y no de los servicios, por lo mismo que el parte del tiempo: quien los
// pinta es el sistema, que no abre conjuntos de datos.
#ifndef NITR0S_TROZOS_H
#define NITR0S_TROZOS_H

#include <stdbool.h>
#include <stdint.h>

// EL NÚMERO SE GUARDA en el aparato: los nuevos van al final.
typedef enum {
    N0_TROZO_NADA = 0,
    N0_TROZO_RECORDATORIOS,
    N0_TROZO_HORARIO,
    N0_TROZO_COMPRA,
    N0_TROZO_CALENDARIO,
    N0_TROZO_CLIMA,
    N0_TROZO__N,
} n0_trozo_que_t;

typedef struct {
    char texto[64];
    char dato[32];      // a la derecha; vacío si no hay
    const char *icono;  // en vez de la casilla, o NULL
    uint8_t marca;      // N0_MARCA_VENCIDO pone el dato en negativo
} n0_trozo_fila_t;

typedef struct {
    const char *titulo;
    char cuenta[32];    // «PENDIENTES: 4», o vacío
    bool casillas;      // lo suyo se marca
    int n, total;       // las filas puestas y las que habría
    n0_trozo_fila_t *f;
} n0_trozo_t;

// Llena `t` con hasta `max` filas, que se dejan en `f`. Sin hora de fiar, `ahora_s` a 0.
// Si se queda en ninguna, ese trozo no se enseña: es cosa de quien lo pide.
// `solo`: tiene la pantalla para él, y el horario sigue con lo de mañana.
void n0_trozo(n0_trozo_t *t, n0_trozo_que_t que, int64_t ahora_s, int32_t desfase_s, n0_trozo_fila_t *f, int max,
              bool solo);
const char *n0_trozo_nombre(n0_trozo_que_t que);

// CUÁLES Y EN QUÉ ORDEN, en un número: cuatro bits cada uno, el de arriba en los de menos
// peso. Cero es ninguno.
#define N0_TROZOS_INICIO 2
#define N0_TROZOS_APAGADO 3
#define N0_TROZOS_DE_FABRICA N0_TROZO_RECORDATORIOS
int n0_trozos_leer(uint32_t v, uint8_t out[N0_TROZOS_APAGADO]);  // cuántos
// Pone o quita uno. Si ya hay `max`, el nuevo se queda el sitio del último.
uint32_t n0_trozos_cambiar(uint32_t v, n0_trozo_que_t que, int max);

#endif
