#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "sunbox.h"

#define ntohl(i) ((((i) & 0xFF000000) >> 24) | (((i) & 0x00FF0000) >> 8) | (((i) & 0x0000FF00) << 8) | (((i) & 0x000000FF) << 24))

// #define WIFI_CONNECTED_BIT BIT0
// #define WIFI_FAIL_BIT      BIT1
// #define EXAMPLE_ESP_MAXIMUM_RETRY  10

// static EventGroupHandle_t s_wifi_event_group;
// static int s_retry_num = 0;


static void event_handler(void* arg,  esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    sunbox_t *sunbox = (sunbox_t*)arg;
    const char* TAG = "wifi station";

    printf("Event Handler base: %s\n", event_base);
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        // if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            // s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        // } else {
        //     xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        // }
        // ESP_LOGI(TAG,"connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        sunbox->ip = ntohl(event->ip_info.ip.addr);
        // uint8_t a1, a2, a3, a4;
        // a4 = (event->ip_info.ip.addr & 0xFF000000) >> 24;
        // a3 = (event->ip_info.ip.addr & 0x00FF0000) >> 16;
        // a2 = (event->ip_info.ip.addr & 0x0000FF00) >> 8;
        // a1 = (event->ip_info.ip.addr & 0x000000FF);
        // sunbox->ip = ((uint32_t)a1 << 24) | ((uint32_t)a2 << 16) | ((uint32_t)a3 << 8) | (uint32_t)a4;
    }
}

void wifi_init_sta(sunbox_t *sunbox)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    if (CONFIG_LOG_MAXIMUM_LEVEL > CONFIG_LOG_DEFAULT_LEVEL) {
        /* If you only want to open more logs in the wifi module, you need to make the max level greater than the default level,
         * and call esp_log_level_set() before esp_wifi_init() to improve the log level of the wifi module. */
        esp_log_level_set("wifi", (esp_log_level_t)CONFIG_LOG_MAXIMUM_LEVEL);
    }
    const char *TAG = "Wifi Init";
    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");








    // s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
                                                        WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        sunbox,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
                                                        IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &event_handler,
                                                        sunbox,
                                                        &instance_got_ip));

    wifi_config_t wifi_config;
    memset(&wifi_config, 0, sizeof(wifi_config));
    printf("Loading wifi credentials...\n");
    printf("  ssid: %s (len %d)\n", sunbox->cfg.wifi_ssid, strnlen(sunbox->cfg.wifi_ssid, sizeof(wifi_config.sta.ssid)) );
    printf("  ssid: %s (len %d)\n", sunbox->cfg.wifi_pw, strnlen(sunbox->cfg.wifi_pw, sizeof(wifi_config.sta.password)) );
    strncpy((char*)wifi_config.sta.ssid, sunbox->cfg.wifi_ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char*)wifi_config.sta.password, sunbox->cfg.wifi_pw, sizeof(wifi_config.sta.password));

    

    //wifi_config_t wifi_config;
    wifi_config.sta.sae_pwe_h2e = WPA3_SAE_PWE_HUNT_AND_PECK;
    wifi_config.sta.sae_h2e_identifier[0] = '\0';
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA) );
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config) );
    ESP_ERROR_CHECK(esp_wifi_start() );

    printf("wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    // EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
    //         WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
    //         pdFALSE,
    //         pdFALSE,
    //         portMAX_DELAY);

    // /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
    //  * happened. */
    // if (bits & WIFI_CONNECTED_BIT) {
    //     printf("connected to ap SSID:%s\n", wifi_config.sta.ssid);
    // } else if (bits & WIFI_FAIL_BIT) {
    //     printf("Failed to connect to SSID:%s\n", wifi_config.sta.ssid);
    // } else {
    //     printf("UNEXPECTED EVENT\n");
    // }
}

esp_err_t update_rssi(sunbox_t *sunbox)
{
    return esp_wifi_sta_get_rssi(&sunbox->wifi_rssi);
}