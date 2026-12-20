#pragma once
#include "esp_err.h"
#include <stdbool.h>
// Setup through a temporary WPA2 AP and local browser; pending OTA images cannot re-provision.
esp_err_t universal_wifi_start(bool pending_verify);
bool universal_wifi_connected(void);
