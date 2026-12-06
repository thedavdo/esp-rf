#pragma once
#include <cstdio>
#define ESP_LOGD(tag, ...) do { if (0) printf(__VA_ARGS__); (void) tag; } while (0)
#define ESP_LOGI(tag, ...) do { if (0) printf(__VA_ARGS__); (void) tag; } while (0)
#define ESP_LOGW(tag, ...) do { if (0) printf(__VA_ARGS__); (void) tag; } while (0)
#define ESP_LOGCONFIG(tag, ...) do { if (0) printf(__VA_ARGS__); (void) tag; } while (0)
#define ONOFF(b) ((b) ? "ON" : "OFF")
#define LOG_FAN(prefix, type, obj) (void) TAG
#define LOG_SWITCH(prefix, type, obj) (void) TAG
