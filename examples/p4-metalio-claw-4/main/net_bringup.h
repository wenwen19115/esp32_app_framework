/*
 * net_bringup.h - Bring up ESP32-C5 WiFi radio over esp-hosted (SDIO).
 */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t breezy_net_up(void);

#ifdef __cplusplus
}
#endif
