// Simulador de escritorio de nitr0S.
//
// Ejecuta el MISMO núcleo que acabará en el aparato —el árbol de vista, el
// renderizador y las fuentes— y lo saca a ficheros PBM de 480x800 y 1 bit,
// que es la resolución y la profundidad reales del panel (nucleo/panel.h).
//
// Eso es lo que hace que una propuesta visual revisada aquí se parezca a lo
// que se verá, en vez de ser una maqueta que luego no cuadra (brief §12.3).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../nucleo/render.h"
#include "pbm.h"

#include "../nucleo/panel.h"

#define ANCHO N0_PANEL_ANCHO
#define ALTO N0_PANEL_ALTO

extern const n0_maqueta_t *const n0_maquetas[];
extern const int n0_n_maquetas;

static uint8_t g_bits[((ANCHO + 7) / 8) * ALTO];

#include "muestras.h"
#include "../nucleo/portada.h"
#include "../nucleo/version.h"


int guion_ejecutar(const char *dir, int tema);
int sincronizar(const char *ruta_provision, const char *host, const char *puerto);
int completo(const char *provision, const char *host, const char *puerto, const char *dir);
int catalogo(void);

int main(int argc, char **argv) {
    const char *dir = (argc > 1) ? argv[1] : ".";
    if (argc > 1 && strcmp(argv[1], "-catalogo") == 0) return catalogo();
    if (argc > 2 && strcmp(argv[2], "-guion") == 0) return guion_ejecutar(dir, argc > 3 ? atoi(argv[3]) : 0);
    if (argc > 4 && strcmp(argv[2], "-sinc") == 0) return sincronizar(argv[3], argv[4], argc > 5 ? argv[5] : "8080");
    if (argc > 4 && strcmp(argv[2], "-completo") == 0)
        return completo(argv[3], argv[4], argc > 5 ? argv[5] : "8080", dir);
    n0_lienzo_t l;
    n0_vista_t v;
    char ruta[512];
    int fallos = 0;

    for (int mi = 0; mi < n0_n_maquetas; mi++) {
        const n0_maqueta_t *m = n0_maquetas[mi];
        printf("maqueta %-8s  %2d filas por página  %s\n", m->nombre,
               n0_filas_por_pagina(m, ALTO), m->descripcion);
        for (int si = 0; si < n0_n_muestras; si++) {
            n0_muestras[si].construir(&v);
            n0_lienzo_init(&l, g_bits, ANCHO, ALTO);
            n0_vista_err_t e = n0_render(&l, &v, m);
            if (e != N0_VISTA_OK) {
                fprintf(stderr, "  %s/%s RECHAZADA: %s\n", m->nombre, n0_muestras[si].nombre,
                        n0_vista_err_str(e));
                fallos++;
                continue;
            }
            snprintf(ruta, sizeof(ruta), "%s/%s-%s.pbm", dir, m->nombre, n0_muestras[si].nombre);
            if (n0_pbm_escribir(&l, ruta) != 0) {
                fprintf(stderr, "  no se pudo escribir %s\n", ruta);
                fallos++;
            }
        }
    }
    // La portada va aparte del bucle de maquetas: no es un árbol de vista. Una por tema.
    {
        extern const n0_fuente_t n0_fuente_marca, n0_fuente_pequena;
        static const struct { const char *sufijo, *estado; int tema; } PORTADAS[] = {
            {"apagado", "APAGADO", 0},
            {"iniciando", "INICIANDO SISTEMA", 0},
            {"apagado-limpio", "APAGADO", 1},
            {"apagado-papel", "APAGADO", 2},
            {"apagado-clasico", "APAGADO", 3},
            {"apagado-cupertino", "APAGADO", 4},
            {"apagado-ventanas", "APAGADO", 5},
            {"encendiendo-ventanas", "ENCENDIENDO", 5},
            {"apagado-outer-wilds", "APAGADO", 6},
            {"apagado-inmersion", "APAGADO", 7},
        };
        for (size_t i = 0; i < sizeof(PORTADAS) / sizeof(PORTADAS[0]); i++) {
            n0_lienzo_init(&l, g_bits, ANCHO, ALTO);
            n0_portada(&l, &n0_fuente_marca, &n0_fuente_pequena,
                       NITR0S_VERSION, PORTADAS[i].estado, n0_tema(PORTADAS[i].tema));
            snprintf(ruta, sizeof(ruta), "%s/portada-%s.pbm", dir, PORTADAS[i].sufijo);
            if (n0_pbm_escribir(&l, ruta) != 0) {
                fprintf(stderr, "  no se pudo escribir %s\n", ruta);
                fallos++;
            }
        }
    }

    printf("%d pantallas escritas en %s\n",
           n0_n_maquetas * n0_n_muestras + 10 - fallos, dir);
    return fallos == 0 ? 0 : 1;
}
