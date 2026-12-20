#include "wifi_setup.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_random.h"
#include "esp_mac.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "esp_timer.h"
#include "esp_system.h"

static EventGroupHandle_t flags;
static atomic_bool sta_active;
static wifi_config_t submitted;
static char token[33];
#define ONLINE BIT0
#define SUBMITTED BIT1
static void event_cb(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base==IP_EVENT && id==IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(flags, ONLINE);
        ip_event_got_ip_t *ip=data;
        ESP_LOGI("wifi", "IP " IPSTR, IP2STR(&ip->ip_info.ip));
    } else if (base==WIFI_EVENT && id==WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(flags, ONLINE);
        if (sta_active) esp_wifi_connect();
    }
}
bool universal_wifi_connected(void) {return flags && (xEventGroupGetBits(flags)&ONLINE);}
static void random_hex(char out[33]) {
    uint8_t bytes[16]; esp_fill_random(bytes,sizeof(bytes));
    for (unsigned i=0;i<sizeof(bytes);i++) snprintf(out+i*2,3,"%02x",bytes[i]);
}
static int hexval(char c) {
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static bool decode(const char *s, char *out, size_t cap) {
    size_t n=0;
    while(*s){
        unsigned char c=*s++;
        if(c=='+')c=' ';
        else if(c=='%'){
            if(!s[0]||!s[1])return false;
            int a=hexval(s[0]),b=hexval(s[1]); if(a<0||b<0)return false;
            c=(a<<4)|b;s+=2;
        }
        if(c<32||c==127||n+1>=cap)return false;
        out[n++]=c;
    }
    out[n]=0;return true;
}
// Answer ordinary DNS A queries with the local portal address.
static atomic_bool dns_running;
static void captive_dns(void *arg) {
    int fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(fd<0)goto done;
    struct timeval timeout={.tv_sec=1,.tv_usec=0};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    struct sockaddr_in local={.sin_family=AF_INET,.sin_port=htons(53),.sin_addr.s_addr=htonl(INADDR_ANY)};
    if(bind(fd,(struct sockaddr*)&local,sizeof(local))<0){close(fd);goto done;}
    while(dns_running){
        uint8_t b[512];struct sockaddr_in peer;socklen_t plen=sizeof(peer);
        int n=recvfrom(fd,b,sizeof(b)-16,0,(struct sockaddr*)&peer,&plen);
        if(n<17 || b[4]!=0 || b[5]!=1 || (b[2]&0xf8))continue;
        size_t p=12;
        while(p<(size_t)n && b[p] && b[p]<=63 && p+1+b[p]<(size_t)n)p+=1+b[p];
        if(p+5>(size_t)n || b[p]!=0)continue;
        p++;
        bool is_a=b[p]==0 && b[p+1]==1 && b[p+2]==0 && b[p+3]==1;
        p+=4;
        b[2]=0x81;b[3]=0x80;b[6]=0;b[7]=is_a?1:0;b[8]=b[9]=b[10]=b[11]=0;
        if(is_a){
            const uint8_t answer[]={0xc0,0x0c,0,1,0,1,0,0,0,0,0,4,192,168,4,1};
            memcpy(b+p,answer,sizeof(answer));p+=sizeof(answer);
        }
        sendto(fd,b,p,0,(struct sockaddr*)&peer,plen);
    }
    close(fd);
done:
    xEventGroupSetBits(flags,BIT2);
    vTaskDelete(NULL);
}
static esp_err_t captive_redirect(httpd_req_t *r) {
    httpd_resp_set_status(r,"302 Found");
    httpd_resp_set_hdr(r,"Location","http://192.168.4.1/");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_sendstr(r,"Open http://192.168.4.1/");
}

static esp_err_t page(httpd_req_t *r) {
    char body[1500];
    snprintf(body,sizeof(body),"<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><title>ESP32 setup</title><h1>Configurazione Wi-Fi ESP32</h1><p>Rete di configurazione aperta: usare solo in un ambiente fidato.</p><form action='/setup' method='post'><input type='hidden' name='token' value='%s'><p>SSID <input name='ssid' maxlength='32' required></p><p>Password <input type='password' name='pass' maxlength='63'></p><button>Connetti</button></form><p>Le credenziali restano sul dispositivo.</p>",token);
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_sendstr(r,body);
}
static esp_err_t post(httpd_req_t *r) {
    if(r->content_len==0||r->content_len>600||(xEventGroupGetBits(flags)&SUBMITTED))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid request");
    char body[601],ssid[33]={0},pass[64]={0},proof[33]={0};
    size_t n=0;
    while(n<r->content_len){
        int count=httpd_req_recv(r,body+n,r->content_len-n);
        if(count<=0)return ESP_FAIL;
        n+=count;
    }
    body[n]=0;
    if(memchr(body,0,n))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid form");
    unsigned seen=0;char *save=NULL;
    for(char *p=strtok_r(body,"&",&save);p;p=strtok_r(NULL,"&",&save)){
        char *eq=strchr(p,'=');if(!eq)goto invalid;*eq++=0;
        unsigned bit;char *dest;size_t cap;
        if(!strcmp(p,"ssid")){bit=1;dest=ssid;cap=sizeof(ssid);}
        else if(!strcmp(p,"pass")){bit=2;dest=pass;cap=sizeof(pass);}
        else if(!strcmp(p,"token")){bit=4;dest=proof;cap=sizeof(proof);}
        else goto invalid;
        if((seen&bit)||!decode(eq,dest,cap))goto invalid;
        seen|=bit;
    }
    if(seen!=7||!ssid[0]||(pass[0]&&strlen(pass)<8)||strcmp(proof,token))goto invalid;
    memset(&submitted,0,sizeof(submitted));
    memcpy(submitted.sta.ssid,ssid,strlen(ssid));
    memcpy(submitted.sta.password,pass,strlen(pass));
    submitted.sta.threshold.authmode=pass[0]?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
    httpd_resp_sendstr(r,"Configurazione ricevuta. La rete di setup verra chiusa; controlla la console USB.");
    xEventGroupSetBits(flags,SUBMITTED);
    return ESP_OK;
invalid:
    return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"SSID/password/token invalidi");
}
static esp_err_t connect_sta(const wifi_config_t *config) {
    sta_active=false;
    esp_wifi_stop();
    xEventGroupClearBits(flags,ONLINE);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA,(wifi_config_t*)config));
    ESP_ERROR_CHECK(esp_wifi_start());
    sta_active=true;
    esp_wifi_connect();
    return (xEventGroupWaitBits(flags,ONLINE,pdFALSE,pdTRUE,pdMS_TO_TICKS(35000))&ONLINE)?ESP_OK:ESP_ERR_TIMEOUT;
}
esp_err_t universal_wifi_start(bool pending_verify) {
    flags=xEventGroupCreate();if(!flags)return ESP_ERR_NO_MEM;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();esp_netif_t *ap_netif=esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event_cb,NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,event_cb,NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    wifi_config_t saved={0};ESP_ERROR_CHECK(esp_wifi_get_config(WIFI_IF_STA,&saved));
    ESP_ERROR_CHECK(esp_wifi_start());
    if(saved.sta.ssid[0]&&connect_sta(&saved)==ESP_OK)return ESP_OK;
    if(pending_verify)return ESP_ERR_TIMEOUT;
    // Never open an unauthenticated AP automatically on a previously configured device.
    if(saved.sta.ssid[0]) {
        ESP_LOGW("wifi","Saved network unavailable; retrying without opening setup AP");
        while(!universal_wifi_connected()) vTaskDelay(pdMS_TO_TICKS(1000));
        return ESP_OK;
    }
    for(;;){
        random_hex(token);
        uint8_t mac[6];ESP_ERROR_CHECK(esp_read_mac(mac,ESP_MAC_WIFI_STA));
        wifi_config_t ap={0};
        snprintf((char*)ap.ap.ssid,sizeof(ap.ap.ssid),"UNIV_%02X%02X%02X",mac[3],mac[4],mac[5]);
        ap.ap.authmode=WIFI_AUTH_OPEN;ap.ap.max_connection=1;ap.ap.channel=1;
        sta_active=false;esp_wifi_stop();
        xEventGroupClearBits(flags,ONLINE|SUBMITTED);
        ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&ap));
        ESP_ERROR_CHECK(esp_wifi_start());
        // Advertise the captive DNS server via DHCP.
        esp_netif_dns_info_t dns={0};
        dns.ip.type=ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4.addr=inet_addr("192.168.4.1");
        esp_netif_dhcps_stop(ap_netif);
        ESP_ERROR_CHECK(esp_netif_set_dns_info(ap_netif,ESP_NETIF_DNS_MAIN,&dns));
        uint8_t offer_dns=1;
        ESP_ERROR_CHECK(esp_netif_dhcps_option(ap_netif,ESP_NETIF_OP_SET,ESP_NETIF_DOMAIN_NAME_SERVER,&offer_dns,sizeof(offer_dns)));
        ESP_ERROR_CHECK(esp_netif_dhcps_start(ap_netif));
        xEventGroupClearBits(flags,BIT2);
        dns_running=true;
        ESP_ERROR_CHECK(xTaskCreate(captive_dns,"captive_dns",4096,NULL,5,NULL)==pdPASS?ESP_OK:ESP_ERR_NO_MEM);
        httpd_handle_t server=NULL;httpd_config_t config=HTTPD_DEFAULT_CONFIG();
        config.uri_match_fn=httpd_uri_match_wildcard;
        ESP_ERROR_CHECK(httpd_start(&server,&config));
        httpd_uri_t get={.uri="/",.method=HTTP_GET,.handler=page};
        httpd_uri_t set={.uri="/setup",.method=HTTP_POST,.handler=post};
        ESP_ERROR_CHECK(httpd_register_uri_handler(server,&get));
        ESP_ERROR_CHECK(httpd_register_uri_handler(server,&set));
        httpd_uri_t redirect={.uri="/*",.method=HTTP_GET,.handler=captive_redirect};
        ESP_ERROR_CHECK(httpd_register_uri_handler(server,&redirect));
        ESP_LOGI("wifi","LOCAL SETUP: open SSID=%s http://192.168.4.1",ap.ap.ssid);
        EventBits_t bits=xEventGroupWaitBits(flags,SUBMITTED,pdFALSE,pdTRUE,pdMS_TO_TICKS(300000));
        vTaskDelay(pdMS_TO_TICKS(500));httpd_stop(server);
        dns_running=false;
        xEventGroupWaitBits(flags,BIT2,pdFALSE,pdTRUE,portMAX_DELAY);
        if(!(bits&SUBMITTED)){
            esp_wifi_stop();
            ESP_LOGW("wifi","Setup expired. Power cycle to retry.");
            for(;;)vTaskDelay(pdMS_TO_TICKS(1000));
        }
        if(connect_sta(&submitted)==ESP_OK){
            ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA,&submitted));
            memset(&submitted,0,sizeof(submitted));return ESP_OK;
        }
        memset(&submitted,0,sizeof(submitted));
        ESP_LOGW("wifi","Connection failed; restarting local setup");
    }
}
