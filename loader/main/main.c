#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_random.h"
#include <stdatomic.h>
#include "nvs_flash.h"
#include "wifi_provisioning/manager.h"
#include "wifi_provisioning/scheme_softap.h"

static const char *TAG = "loader";
static EventGroupHandle_t events;
#define CONNECTED BIT0
static atomic_bool provisioning_active = false;

static void handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START && !provisioning_active) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(events, CONNECTED);
        if (!provisioning_active) esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(events, CONNECTED);
        ip_event_got_ip_t *ip = data;
        ESP_LOGI(TAG, "IP: " IPSTR, IP2STR(&ip->ip_info.ip));
    } else if (base == WIFI_PROV_EVENT && id == WIFI_PROV_END) {
        provisioning_active = false;
        wifi_prov_mgr_deinit();
    }
}

void app_main(void)
{
    // Do not erase NVS automatically: preserve existing credentials.
    ESP_ERROR_CHECK(nvs_flash_init());
    events = xEventGroupCreate();
    configASSERT(events);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_PROV_EVENT, ESP_EVENT_ANY_ID, handler, NULL));
    wifi_prov_mgr_config_t prov = {.scheme = wifi_prov_scheme_softap,
                                  .scheme_event_handler = WIFI_PROV_EVENT_HANDLER_NONE};
    ESP_ERROR_CHECK(wifi_prov_mgr_init(prov));
    bool provisioned = false;
    ESP_ERROR_CHECK(wifi_prov_mgr_is_provisioned(&provisioned));
    if (!provisioned) {
        uint8_t mac[6];
        ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
        char name[24], pop[25], apkey[25];
        snprintf(name, sizeof(name), "UNIV_%02X%02X%02X", mac[3], mac[4], mac[5]);
        // Random per provisioning session; displayed on physical serial console only.
        snprintf(pop, sizeof(pop), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
        snprintf(apkey, sizeof(apkey), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
        provisioning_active = true;
        ESP_LOGI(TAG, "Local setup: SSID=%s WPA2=%s PoP=%s", name, apkey, pop);
        ESP_ERROR_CHECK(wifi_prov_mgr_start_provisioning(WIFI_PROV_SECURITY_1, pop, name, apkey));
        // Keep PoP storage alive throughout provisioning.
        xEventGroupWaitBits(events, CONNECTED, pdFALSE, pdTRUE, portMAX_DELAY);
        while (provisioning_active) vTaskDelay(pdMS_TO_TICKS(100));
    } else {
        wifi_prov_mgr_deinit();
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_start());
        xEventGroupWaitBits(events, CONNECTED, pdFALSE, pdTRUE, portMAX_DELAY);
    }
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(running, &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
    }
    ESP_LOGI(TAG, "Network ready; running %s. Remote OTA disabled until signed release verification is implemented.", running->label);
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
}
