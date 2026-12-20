// De mentira: lo justo de esp_rtc_time.h para comprobar la sintaxis.
#pragma once
#include <stdint.h>

// El tiempo acumulado desde el primer encendido, contado con el oscilador RC
// del RTC. Sobrevive al reinicio y al sueño profundo.
uint64_t esp_rtc_get_time_us(void);
