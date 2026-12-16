// CABECERA DE MENTIRA. Copiada de ESP-IDF v6.1, solo lo que usa nitr0S.
//
// Está aquí para que esp32/comprobar-sintaxis.sh pueda compilar red.c en el
// ordenador, sin ESP-IDF. No se usa para construir el firmware de verdad: eso
// lo hace idf.py con las cabeceras auténticas.
//
// Si los números de aquí dejan de coincidir con los de ESP-IDF, lo que falla
// es la comprobación de sintaxis y no el aparato. Aun así se copian tal cual:
// una constante «parecida» en una cabecera de mentira es una trampa esperando.
#ifndef NITR0S_MENTIRA_ESP_TLS_H
#define NITR0S_MENTIRA_ESP_TLS_H

#include "esp_err.h"

#define ESP_ERR_ESP_TLS_BASE 0x8000

#define ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME (ESP_ERR_ESP_TLS_BASE + 0x01)
#define ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST (ESP_ERR_ESP_TLS_BASE + 0x04)
#define ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT (ESP_ERR_ESP_TLS_BASE + 0x06)
#define ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED (ESP_ERR_ESP_TLS_BASE + 0x1A)

#endif
