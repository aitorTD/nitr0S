#pragma once
#include "freertos/FreeRTOS.h"
typedef void *TaskHandle_t;
typedef unsigned UBaseType_t;
typedef void (*TaskFunction_t)(void *);
#define pdPASS 1
int xTaskCreatePinnedToCore(TaskFunction_t f, const char *nombre, uint32_t pila, void *arg, UBaseType_t prio,
                            TaskHandle_t *sale, int nucleo);
void vTaskDelete(TaskHandle_t);
void vTaskDelay(TickType_t t);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
int xTaskNotifyGive(TaskHandle_t t);
uint32_t ulTaskNotifyTake(int borrar, TickType_t t);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t);
