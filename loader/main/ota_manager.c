#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <errno.h>
#include "sdkconfig.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "nvs.h"
#include "ota_manager.h"
#include "ota_policy.h"

#if defined(CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT) && CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT
static uint32_t seq(const char *s){
    if(!s||!*s||*s=='0')return 0;
    for(const char *p=s;*p;p++)if(*p<'0'||*p>'9')return 0;
    errno=0;unsigned long long v=strtoull(s,NULL,10);
    return errno||v>=UINT32_MAX?0:(uint32_t)v;
}
#endif
esp_err_t universal_ota_install(const char *url)
{
#if defined(CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT) && CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT
    if (!url || strncmp(url,"https://",8)!=0) return ESP_ERR_INVALID_ARG;
    const esp_app_desc_t *running=esp_app_get_description();
    uint32_t current=seq(running->version),attempted=0;
    if(!current)return ESP_ERR_INVALID_VERSION;
    nvs_handle_t nvs;
    esp_err_t err=nvs_open("ota_policy",NVS_READWRITE,&nvs);
    if(err!=ESP_OK)return err;
    err=nvs_get_u32(nvs,"attempted",&attempted);
    if(err!=ESP_OK&&err!=ESP_ERR_NVS_NOT_FOUND){nvs_close(nvs);return err;}
    if(attempted>current)current=attempted;
    esp_http_client_config_t http={.url=url,.crt_bundle_attach=esp_crt_bundle_attach,.timeout_ms=30000,.buffer_size=8192,.buffer_size_tx=4096,.max_redirection_count=4};
    esp_https_ota_config_t config={.http_config=&http};
    esp_https_ota_handle_t handle=NULL;
    err=esp_https_ota_begin(&config,&handle);
    if(err!=ESP_OK){nvs_close(nvs);return err;}
    esp_app_desc_t incoming;
    err=esp_https_ota_get_img_desc(handle,&incoming);
    if(err!=ESP_OK)goto abort;
    if(!memchr(incoming.project_name,0,sizeof(incoming.project_name))||!memchr(incoming.version,0,sizeof(incoming.version))){err=ESP_ERR_INVALID_VERSION;goto abort;}
    uint32_t candidate=seq(incoming.version);
    // Signed project name encodes board profile and development channel.
    if(!ota_policy_allows(current,candidate,incoming.project_name,running->project_name,"nanoc6-4mb","nanoc6-4mb","dev","dev")){err=ESP_ERR_INVALID_VERSION;goto abort;}
    do{err=esp_https_ota_perform(handle);}while(err==ESP_ERR_HTTPS_OTA_IN_PROGRESS);
    if(err!=ESP_OK)goto abort;
    if(!esp_https_ota_is_complete_data_received(handle)){err=ESP_FAIL;goto abort;}
    // Native ESP-IDF validates the signed image before selecting its boot slot.
    err=esp_https_ota_finish(handle);
    if(err==ESP_OK){
        err=nvs_set_u32(nvs,"attempted",candidate);
        if(err==ESP_OK)err=nvs_commit(nvs);
        if(err!=ESP_OK)ESP_ERROR_CHECK(esp_ota_set_boot_partition(esp_ota_get_running_partition()));
    }
    nvs_close(nvs);
    return err;
abort:
    esp_https_ota_abort(handle);
    nvs_close(nvs);
    return err;
#else
    (void)url;
    ESP_LOGW("ota","OTA disabled: signed update verification not configured");
    return ESP_ERR_NOT_SUPPORTED;
#endif
}
