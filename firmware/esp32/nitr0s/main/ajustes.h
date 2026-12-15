// ajustes — lo que el aparato sabe de sí mismo, en NVS y en ningún otro sitio.
//
// QUÉ GUARDA: su identidad (device_id y el secreto con el que firma los
// sobres), las credenciales de la red y la URL del servidor.
//
// POR QUÉ NVS Y NO LA TARJETA: el firmware de fábrica guarda el SSID y la
// contraseña del wifi EN CLARO en XTCache/ota_config.json, en una FAT que se
// monta sola en cualquier ordenador al que se enchufe el aparato (dossier
// F-19). Eso es el hallazgo que hizo que el brief exija NVS para las
// credenciales de red. NVS está en la flash interna, no se monta en ningún
// sitio, y no sale en el volcado que se publica.
//
// ESTA PARTICIÓN NVS ES LA DE FÁBRICA y se comparte con el firmware original,
// que guarda ahí su calibración de radio (phy_init). Por eso aquí NO SE BORRA
// NVS NUNCA: se escriben claves en un espacio de nombres propio y se deja el
// resto en paz. Borrarla dejaría el aparato sin calibración de radio.
//
// CÓMO ENTRAN: por la consola USB, una vez, cuando faltan. Nunca por un
// fichero en la tarjeta, nunca compiladas dentro de la imagen —una imagen con
// la contraseña dentro es una contraseña publicada en cuanto alguien lee el
// flash— y nunca por la red, que es lo que se está intentando levantar.
#ifndef NITR0S_AJUSTES_H
#define NITR0S_AJUSTES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AJUSTES_ESPACIO "nitr0s"
#define AJUSTES_MAX_SECRETO 64
#define AJUSTES_MAX_SSID 32
#define AJUSTES_MAX_CLAVE 64
#define AJUSTES_MAX_URL 128

// Abre NVS. Si estuviera sin formatear o de otra versión, lo dice y SIGUE SIN
// BORRARLO: aquí no se llama a nvs_flash_erase() ni aunque ESP-IDF lo sugiera.
bool ajustes_init(void);

// La identidad del aparato. Devuelve false si todavía no está aprovisionado.
bool ajustes_identidad(uint64_t *device_id, uint8_t *secreto, size_t cap, size_t *n);
bool ajustes_fijar_identidad(uint64_t device_id, const uint8_t *secreto, size_t n);

bool ajustes_wifi(char *ssid, size_t ssid_cap, char *clave, size_t clave_cap);
bool ajustes_fijar_wifi(const char *ssid, const char *clave);

// URL base del servidor, sin barra final. Si no hay, devuelve false.
bool ajustes_servidor(char *url, size_t cap);
bool ajustes_fijar_servidor(const char *url);

// La marca de agua de subida: hasta qué byte del registro se confirmó. Volver
// a mandar lo ya mandado es inocuo —las operaciones llevan clave de
// idempotencia (autor, lamport)— pero son bytes de radio, que es lo caro.
uint64_t ajustes_marca(void);
bool ajustes_fijar_marca(uint64_t bytes);

// Pide por la consola USB lo que falte, y lo guarda. Bloquea: solo se llama
// cuando el aparato no puede funcionar sin ello. Devuelve false si no se pudo.
bool ajustes_pedir_por_consola(void);

#endif
