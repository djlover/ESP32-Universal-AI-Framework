#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "wifi_setup.h"
#include "ota_manager.h"
#include "sdkconfig.h"

void app_main(void)
{
    const esp_app_desc_t *app=esp_app_get_description();
    ESP_LOGI("loader","BOOT project=%s version=%s",app->project_name,app->version);
    const esp_partition_t *running=esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    bool pending=esp_ota_get_state_partition(running,&state)==ESP_OK && state==ESP_OTA_IMG_PENDING_VERIFY;
    ESP_ERROR_CHECK(nvs_flash_init());
    esp_err_t err=universal_wifi_start(pending);
    if(pending){
        if(err!=ESP_OK){esp_ota_mark_app_invalid_rollback_and_reboot();esp_restart();}
        for(int i=0;i<15;i++){
            vTaskDelay(pdMS_TO_TICKS(1000));
            if(!universal_wifi_connected()){esp_ota_mark_app_invalid_rollback_and_reboot();esp_restart();}
        }
        ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI("loader","HEALTH OK version=%s slot=%s",app->version,running->label);
#if defined(CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT) && CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT
    if(strcmp(app->project_name,"univ_nanoc6_dev")==0){
        esp_sntp_config_t config=ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        ESP_ERROR_CHECK(esp_netif_sntp_init(&config));
        while(esp_netif_sntp_sync_wait(pdMS_TO_TICKS(15000))!=ESP_OK)vTaskDelay(pdMS_TO_TICKS(5000));
        for(;;){
            if(universal_wifi_connected() && universal_ota_install("https://github.com/djlover/ESP32-Universal-AI-Framework/releases/download/nanoc6-dev/firmware.bin")==ESP_OK){
                ESP_LOGI("loader","OTA accepted; rebooting");
                esp_restart();
            }
            vTaskDelay(pdMS_TO_TICKS(60000));
        }
    }
#endif
    ESP_LOGW("loader","Unsigned development build: automatic OTA disabled");
    for(;;)vTaskDelay(pdMS_TO_TICKS(1000));
}
