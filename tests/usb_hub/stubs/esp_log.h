#pragma once
#include <inttypes.h>
#include <stdio.h>
#define LOGX(l, t, f, ...) do { if (getenv("V")) printf("      " l " " f "\n", ##__VA_ARGS__); (void)(t); } while (0)
#define ESP_LOGE(t, f, ...) LOGX("E", t, f, ##__VA_ARGS__)
#define ESP_LOGW(t, f, ...) LOGX("W", t, f, ##__VA_ARGS__)
#define ESP_LOGI(t, f, ...) LOGX("I", t, f, ##__VA_ARGS__)
#define ESP_LOGD(t, f, ...) LOGX("D", t, f, ##__VA_ARGS__)
