// Stands in for ESPHome's log and clock: the words go to the error output.
#pragma once
#include <cstdint>
#include <cstdio>
#define ESP_LOGE(tag, ...) (fprintf(stderr, __VA_ARGS__), fputc('\n', stderr))
#define ESP_LOGW ESP_LOGE
#define ESP_LOGI ESP_LOGE
inline uint32_t millis() { return 0; }
