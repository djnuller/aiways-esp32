#pragma once
#include <stdbool.h>
#include <stddef.h>
#define AUTOMATIC_APN "@auto"
#define CONFIG_LIMIT 512
typedef struct {
    char ssid[33];
    char password[64];
    char apn[101];
    unsigned channel, clients;
} hotspot_config_t;
bool parse_config(const unsigned char *raw, size_t size, hotspot_config_t *out);
bool valid_apn(const char *value);
