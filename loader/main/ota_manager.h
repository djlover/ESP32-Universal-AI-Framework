#pragma once
#include "esp_err.h"
// Call only after network and time synchronization, with a project-specific,
// trusted HTTPS URL and a signed build. Does not reboot automatically.
esp_err_t universal_ota_install(const char *url);
