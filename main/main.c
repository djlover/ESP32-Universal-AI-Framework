#include "esp_log.h"
#include "esp_system.h"
#include "esp_app_desc.h"
void app_main(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI("universal", "Build smoke test: %s %s", app->project_name, app->version);
    ESP_LOGI("universal", "Free heap: %lu", (unsigned long)esp_get_free_heap_size());
    // Bootstrap only: no OTA or remote deployment until security and recovery are implemented.
}
