#pragma once
#define ESP_LOG_NONE 0
void esp_log_level_set(const char*, int);
#include <stdio.h>
#define ESP_LOGE(etq, ...) do { (void)(etq); printf(__VA_ARGS__); putchar('\n'); } while (0)
#define ESP_LOGW(etq, ...) ESP_LOGE(etq, __VA_ARGS__)
#define ESP_LOGI(etq, ...) ESP_LOGE(etq, __VA_ARGS__)
#define ESP_LOGD(etq, ...) ESP_LOGE(etq, __VA_ARGS__)
