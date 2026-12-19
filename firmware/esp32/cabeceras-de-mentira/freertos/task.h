#pragma once
#include "freertos/FreeRTOS.h"
typedef void *TaskHandle_t;
typedef unsigned UBaseType_t;
void vTaskDelay(TickType_t t);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t);
