idf_component_register(SRCS "main.c" "ota_manager.c" INCLUDE_DIRS "." REQUIRES nvs_flash esp_wifi esp_event esp_netif wifi_provisioning esp_https_ota esp_http_client app_update mbedtls esp_timer)
