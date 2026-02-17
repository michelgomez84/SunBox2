#include "gpio_config.h"
#include "peripheral_functions.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "math.h"
#include "esp_timer.h"
#include "sunbox.h"
#include "wifi.h"
#include "rfid_driver.h"
#include "radiolib_driver.h"


#define EPAPER_TASK_INTERVAL_MS      5000
#define RFID_TASK_INTERVAL_MS        20
#define LORA_TASK_INTERVAL_MS        3000
#define MQTT_TASK_INTERVAL_MS        1000
#define ADC_INPUTS_TASK_INTERVAL_MS  1000
#define STATE_UPDATE_INTERVAL_MS     10
#define HWM_MONITOR_INTERVAL_MS      10000




void gpio_inputs_task(void *param)
{
    sunbox_t *sunbox = (sunbox_t*)param;
    gpio_config_pins();
    gpio_config_adc(sunbox);
    while(1)
    {
        xSemaphoreTake(sunbox->mutex, portMAX_DELAY);
        gpio_read_all(sunbox);
        xSemaphoreGive(sunbox->mutex);

        vTaskDelay(pdMS_TO_TICKS(ADC_INPUTS_TASK_INTERVAL_MS));
    }
}

void mqtt_task(void *param)
{
    sunbox_t *sunbox = (sunbox_t*)param;
    mqtt_init(sunbox);
    while(1)
    {
        xSemaphoreTake(sunbox->mutex, portMAX_DELAY);
        mqtt_dowork(sunbox);
        xSemaphoreGive(sunbox->mutex);

        vTaskDelay(pdMS_TO_TICKS(MQTT_TASK_INTERVAL_MS));
    }
}

void epaper_task(void *param)
{
    sunbox_t *sunbox = (sunbox_t*)param;
    ePaper_init(sunbox);
    while(1)
    {
        xSemaphoreTake(sunbox->mutex, portMAX_DELAY);
        ePaper_dowork(sunbox);
        xSemaphoreGive(sunbox->mutex);

        vTaskDelay(pdMS_TO_TICKS(EPAPER_TASK_INTERVAL_MS));
    }
}

void rfid_task(void *param)
{
    sunbox_t *sunbox = (sunbox_t*)param;
    rfid_init(&(sunbox->rfid), RFID_SDA_PIN, RFID_SCL_PIN);
    while(1)
    {
        uint8_t *buf = rfid_dowork(sunbox->rfid);
        if(buf)
        {
            if(sunbox->state[ACTUAL].isLocked && rfid_validate_pin(buf))
            {
                printf("valid pin found, opening door...\n");
                xSemaphoreTake(sunbox->mutex, portMAX_DELAY);
                sunbox->state[DESIRED].isLocked=false;
                xSemaphoreGive(sunbox->mutex);
            }
            free(buf);
        }
        else
        {
            // printf("No RFID found...\n");
        }
        vTaskDelay(pdMS_TO_TICKS(RFID_TASK_INTERVAL_MS));
    }
}

void lora_task(void *param)
{
    sunbox_t *sunbox = (sunbox_t*)param;

    radiolib_pins_t pins = 
    {
        .RADIO_SCK = LoRa_SCK_PIN,
        .RADIO_MISO = LoRa_MISO_PIN,
        .RADIO_MOSI = LoRa_MOSI_PIN,
        .RADIO_NSS = LoRa_NSS_PIN,
        .RADIO_IRQ = LoRa_DIO1_PIN,
        .RADIO_RST = LoRa_RST_PIN,
        .RADIO_GPIO = LoRa_BUSY_PIN,
    };


    if(!radiolib_init(&(sunbox->lora), pins))
    {
        printf("LoRa radio failed to initialize!\n");
        vTaskDelete(NULL);
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(1500));


    uint32_t counter = 0;
    char msg[64];

    while(1)
    {
        lora_test(sunbox->lora, &(sunbox->lora_sig), msg, sizeof(msg), &counter);
        vTaskDelay(pdMS_TO_TICKS(LORA_TASK_INTERVAL_MS));
    }
}

extern "C" void app_main(void)
{
    sunbox_t *sunbox = (sunbox_t*)malloc(sizeof(*sunbox));
    sunbox_init(sunbox);

    TaskHandle_t tsk_epaper, tsk_mqtt, tsk_rfid, tsk_gpio_inputs, tsk_lora;

    xTaskCreate(gpio_inputs_task, "adc_inputs", 4096, sunbox, 5, &tsk_gpio_inputs);
    xTaskCreate(epaper_task, "epaper", 4096, sunbox, 5, &tsk_epaper);
    xTaskCreate(rfid_task, "rfid", 4096, sunbox, 5, &tsk_rfid);
    xTaskCreate(lora_task, "LoRa", 4096, sunbox, 5, &tsk_lora);

    wifi_init_sta(sunbox);

    // Don't start the MQTT thread if we are in engineering test mode
    if(!sunbox->test_mode)
        xTaskCreate(mqtt_task, "mqtt_client_task", 4096, sunbox, 5, &tsk_mqtt);


    int32_t current_time = 0;
    int32_t time_lapsed = 0;
    uint32_t hwm_timer = 0;
    
    while (1)
    {
        // Use internal timer to create pseudo realtime updates
        time_lapsed = current_time;
        current_time = esp_timer_get_time() / 1000;
        time_lapsed = current_time - time_lapsed;

        // Monitor High Watermark for stack overflow potential
        hwm_timer += time_lapsed;
        // if( sunbox->test_mode && hwm_timer > HWM_MONITOR_INTERVAL_MS )
        // {
        //     printf("HWMs...  ePaper: %ld, rfid: %ld, adc inputs: %ld\n", 
        //     // printf("HWMs...  ePaper: %ld, mqtt %ld, rfid: %ld, adc inputs: %ld\n", 
        //                                         (uint32_t)uxTaskGetStackHighWaterMark(tsk_epaper), 
        //                                         // (uint32_t)uxTaskGetStackHighWaterMark(tsk_mqtt),
        //                                         (uint32_t)uxTaskGetStackHighWaterMark(tsk_rfid),
        //                                         (uint32_t)uxTaskGetStackHighWaterMark(tsk_gpio_inputs));

                                                
        //     hwm_timer = 0;
        // }

        // update the ACTUAL state based on the DESIRED state -- note: this is a blocking function
        sunbox_update_state(sunbox, time_lapsed);

        vTaskDelay(pdMS_TO_TICKS(STATE_UPDATE_INTERVAL_MS));
    }
}


