#pragma once
#include <stdint.h>
#define pdMS_TO_TICKS(x) (x)
#define pdTRUE 1
#define pdFALSE 0
typedef uint32_t TickType_t;
typedef int BaseType_t;
void portYIELD_FROM_ISR(void);

// El cerrojo de sección crítica. En ESP-IDF es un spinlock de verdad; aquí
// solo hace falta que exista para que la comprobación de sintaxis lea el
// código que lo usa.
typedef struct { uint32_t owner; uint32_t count; } portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {0, 0}
void portENTER_CRITICAL(portMUX_TYPE *mux);
void portEXIT_CRITICAL(portMUX_TYPE *mux);
