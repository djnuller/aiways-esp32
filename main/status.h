#pragma once
#include "config.h"
#include "esp_err.h"

esp_err_t status_start(hotspot_config_t *settings, bool storage_ready);
void status_step(const char *step, int signal);
void status_carrier(const char *network, const char *name, const char *apn);
void status_clients(int change);
bool boot_pressed(void);
