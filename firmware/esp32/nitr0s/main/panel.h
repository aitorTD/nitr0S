// panel — la tinta electrónica: el lienzo de 1 bit, en el UC8279.
//
// Con lo que hay en patas.h no se inventa nada: si no sabe dónde está el panel, no se escribe en
// ninguna pata.
//
// LAS FORMAS DE ONDA SON LAS QUE EL PANEL TRAE GRABADAS. Las del firmware de fábrica no se pueden
// publicar con licencia MIT (TERCEROS.md).
#ifndef NITR0S_PANEL_DRV_H
#define NITR0S_PANEL_DRV_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/gfx.h"
#include "panel_transponer.h"

// A partir de aquí se da por colgado. Un barrido completo son 1,3 s.
#define PANEL_ESPERA_MS 5000

typedef enum {
    PANEL_OK = 0,
    PANEL_SIN_MAPA,   // patas.h no sabe dónde está: NO se ha tocado nada
    PANEL_SIN_BUS,    // el SPI no se pudo abrir
    PANEL_COLGADO,    // el panel no soltó la línea de ocupado
} panel_err_t;

const char *panel_err_str(panel_err_t e);

// Abre el bus y despierta el panel.
panel_err_t panel_init(void);
bool panel_listo(void);

// EL COMPLETO. Lleva cada píxel a negro y a blanco varias veces: tarda 1,3 s, parpadea y no deja
// restos. Vale sin saber qué hay en el cristal. `bits` es un lienzo entero, un bit por píxel.
panel_err_t panel_pintar(const uint8_t *bits);

// El mismo, partiendo del negativo de la imagen, para que el fondo también se mueva: es el que
// quita los restos de los rápidos (F-38c).
panel_err_t panel_pintar_limpiando(const uint8_t *bits);

// EL RÁPIDO. Va directo de lo que hay a lo que tiene que haber, en 450 ms, y deja restos: hay que
// limpiar cada pocos. Solo se barren las columnas de `donde`; fuera, el cristal se queda como está.
// El alto no abarata nada, porque lo que recorre el barrido son columnas (F-40).
//
// VUELVE CUANDO EL CRISTAL EMPIEZA A CAMBIAR, no cuando acaba, y deja el panel encendido para que el
// siguiente no pague el encendido. Quien no vaya a pintar enseguida, panel_reposar().
//
// Si no se sabe qué hay en el cristal, es un completo.
panel_err_t panel_pintar_rapido(const uint8_t *bits, n0_rect_t donde);

// Decir qué hay YA en el cristal, sin pintar nada: después vale un rápido aunque el panel acabe de
// abrirse. Hay que SABERLO; con otra imagen el rápido dejaría restos.
panel_err_t panel_sembrar(const uint8_t *bits);

// CALIBRAR: todo a negro y a blanco, `pasadas` veces. Descarga la tinta que se quedó a medio girar,
// que una forma de onda normal no toca. Tarda segundos, parpadea y acaba en blanco.
panel_err_t panel_calibrar(int pasadas);

// Que acabe el rápido que haya en marcha.
panel_err_t panel_esperar(void);

// Apaga las tensiones del panel si lleva `ms` sin barrer. Con cero espera al barrido en marcha; con
// más, nunca. Hay que llamarlo a menudo mientras se navega, y con cero antes de dormir o de
// ponerse a algo largo.
void panel_reposar(int ms);

// Sueño profundo del panel. ANTES de dormir: sin él se queda consumiendo. La tinta aguanta sola.
void panel_dormir(void);

#endif
