#pragma once
#include <stdint.h>
typedef uint32_t TickType_t;
#define pdMS_TO_TICKS(x) (x)
static inline void vTaskDelay(TickType_t t) { (void)t; }
