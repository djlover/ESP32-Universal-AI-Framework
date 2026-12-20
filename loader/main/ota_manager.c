#include <string.h>
#include "sdkconfig.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_ota_ops.h"
#include "esp_log.h"
#include "ota_manager.h"

esp_err_t universal_ota_install(const char *url)
{
#if defined(CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT) && CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT
    if (!url || strncmp(url, "https://", 8) != 0) return ESP_ERR_INVALID_ARG;
    esp_http_client_config_t http = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .disable_auto_redirect = true,
    };
    esp_https_ota_config_t config = {.http_config = &http};
    esp_https_ota_handle_t handle = NULL;
    esp_err_t err = esp_https_ota_begin(&config, &handle);
    if (err != ESP_OK) return err;
    esp_app_desc_t incoming;
    err = esp_https_ota_get_img_desc(handle, &incoming);
    if (err != ESP_OK) goto abort;
    const esp_app_desc_t *running = esp_app_get_description();
    if (strncmp(incoming.project_name, running->project_name, sizeof(incoming.project_name)) != 0 ||
        strncmp(incoming.version, running->version, sizeof(incoming.version)) == 0) {
        err = ESP_ERR_INVALID_VERSION;
        goto abort;
    }
    do {
        err = esp_https_ota_perform(handle);
    } while (err == ESP_ERR_HTTPS_OTA_IN_PROGRESS);
    if (err != ESP_OK) goto abort;
    if (!esp_https_ota_is_complete_data_received(handle)) {
        err = ESP_FAIL;
        goto abort;
    }
    // ESP-IDF verifies the configured application signature before accepting the image.
    return esp_https_ota_finish(handle);
abort:
    esp_https_ota_abort(handle);
    return err;
#else
    (void)url;
    ESP_LOGW("ota", "OTA disabled: signed update verification not configured");
    return ESP_ERR_NOT_SUPPORTED;
#endif
}
