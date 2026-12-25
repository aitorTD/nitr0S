// clima — el parte del tiempo y la previsión de la semana.
//
// Los baja la Pi de AEMET y llegan como campos de una entidad; el aparato no habla con nadie
// más. El otro lado es servidor/internal/tiempo/prevision.go.
#ifndef NITR0S_CLIMA_H
#define NITR0S_CLIMA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Los tres cielos de la primera versión. Siguen viajando, y son los que quedan si la Pi
// está sin actualizar.
typedef enum { N0_CIELO_SOL = 0, N0_CIELO_NUBE = 1, N0_CIELO_LLUVIA = 2 } n0_cielo_t;

// Los de la previsión. Mismos números que en el servidor.
typedef enum {
    N0_FINO_DESPEJADO = 0,
    N0_FINO_INTERVALOS,
    N0_FINO_NUBLADO,
    N0_FINO_NIEBLA,
    N0_FINO_LLOVIZNA,
    N0_FINO_LLUVIA,
    N0_FINO_CHUBASCOS,
    N0_FINO_NIEVE,
    N0_FINO_TORMENTA,
    N0_FINO_CALIMA,
    N0_FINO__N,
} n0_cielo_fino_t;

typedef struct {
    int16_t grados;
    uint8_t cielo;     // n0_cielo_t
    uint8_t fino;      // n0_cielo_fino_t; N0_FINO__N si la Pi no lo manda
    int16_t humedad;   // %, -1 si no viene
    int64_t medido_s;  // unix UTC de la MEDIDA, 0 si no se sabe
} n0_tiempo_dato_t;

#define N0_CLIMA_SIN_DATO 255
#define N0_CLIMA_DIAS 10
#define N0_CLIMA_TRAMOS (N0_CLIMA_DIAS * 8)

typedef struct {
    uint8_t cielo;
    int8_t max, min;
    uint8_t prob;       // %, o SIN_DATO
    uint16_t litros;    // décimas de mm
    uint8_t viento;     // km/h, o SIN_DATO
    uint8_t humedad;    // %, o SIN_DATO
    uint16_t amanece, anochece;  // minutos desde medianoche
} n0_clima_dia_t;

typedef struct {
    uint8_t cielo;
    int8_t grados;
    uint8_t prob;
} n0_clima_tramo_t;

typedef struct {
    uint8_t cielo, prob;  // o SIN_DATO
} n0_clima_mitad_t;

typedef struct {
    int32_t desfase_s;  // hora local menos UTC
    int32_t primer;     // el primer día, en días desde 1970
    int16_t n_dias, n_tramos;
    char ciudad[24];
    n0_clima_dia_t dias[N0_CLIMA_DIAS];
    n0_clima_tramo_t tramos[N0_CLIMA_TRAMOS];  // de tres horas, desde medianoche
    // Lo del detalle. AEMET da las horas y los litros de hoy y de mañana; de los dos días que
    // siguen, el cielo de la mañana y el de la tarde.
    int64_t elaborada_s;  // unix UTC, 0 si no ha llegado
    int16_t n_litros, n_mitades;  // de cuántos días se saben
    n0_clima_mitad_t mitades[N0_CLIMA_DIAS][2];
} n0_prevision_t;

// Falso si no se entiende entera, y entonces `out` queda sin días.
bool n0_prevision_leer(const uint8_t *b, size_t n, n0_prevision_t *out);

// El detalle va en otro campo, que una Pi sin actualizar no manda. Falso, y `p` como estaba, si
// no se entiende o es de otra previsión.
bool n0_detalle_leer(const uint8_t *b, size_t n, n0_prevision_t *p);

// El dibujo (para n0_icono) y el nombre de un cielo. De noche no se pinta un sol.
const char *n0_cielo_icono(uint8_t fino, bool noche);
const char *n0_cielo_nombre(uint8_t fino);

// ¿Es de noche a ese minuto de ese día?
bool n0_clima_noche(const n0_clima_dia_t *d, int minuto);

// Un poco de calendario, que en el núcleo no hay <time.h>. Días desde 1970.
void n0_dia_civil(int32_t dia, int *d, int *mes);  // mes de 1 a 12
int n0_dia_semana(int32_t dia);                    // 0 es domingo
extern const char *const N0_DIAS_SEMANA[7];
extern const char *const N0_MESES_CORTOS[12];

#endif
