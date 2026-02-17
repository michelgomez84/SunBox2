#include <stdio.h>
#include "esp_log.h"

#include "radiolib_driver.h"
// #include "hal/ESP32S3Hal/Esp32S3Hal.hpp" // HAL not present in current RadioLib version

#include <exception>


bool radiolib_init(void **sunbox_radio, radiolib_pins_t pins)
{
    // NOTE: ESP32S3 HAL not present in current RadioLib version
    // LoRa functionality disabled until proper HAL is implemented
    ESP_LOGW("RadioLib", "ESP32S3 HAL not available - LoRa disabled");
    *sunbox_radio = nullptr;
    return false;
    
    /*
    Esp32S3Hal *hal = new Esp32S3Hal(pins.RADIO_SCK, pins.RADIO_MISO, pins.RADIO_MOSI);
    //Esp32S3Hal hal(pins.RADIO_SCK, pins.RADIO_MISO, pins.RADIO_MOSI);
    Module *mod = new Module(hal, pins.RADIO_NSS, pins.RADIO_IRQ, pins.RADIO_RST, pins.RADIO_GPIO);
    SX1262 *radio = new SX1262(mod);
    *sunbox_radio = radio;
    const char* TAG = "RadioLib Init";

    printf("radiolib init, radio: %p\n", radio);

    int16_t state = radio->begin(915.0, 125.0, 9, 7, 0x12, 22, 8, 1.6, false);
    if (state == RADIOLIB_ERR_NONE) {
        ESP_LOGI(TAG, "Radio initialized OK");
    } else {
        ESP_LOGE(TAG, "Radio init failed: %d", state);
        return false;
    }

    // Configure parameters (EU868)
    radio->setFrequency(915.0);
    radio->setBandwidth(125.0);
    radio->setSpreadingFactor(9);
    radio->setCodingRate(7);
    radio->setOutputPower(22);
    radio->setCRC(true);
    printf("Freq:915.0MHz, SF:9 BW:125kHz\n");

    return true;
    */
}

void radiolib_dowork()
{
    // NYI
}

void lora_test(void *sunbox_radio, int *rssi, char *msg, uint8_t msg_len, uint32_t *counter)
{
    // LoRa disabled - HAL not available
    if (sunbox_radio == nullptr) {
        return;
    }
    
    /* Original implementation - disabled until HAL is available
    SX1262 *radio = (SX1262*)sunbox_radio;
    printf("lora test, radio: %p\n", sunbox_radio);
    const char* TAG = "LoRa test";

    // ==== Transmit loop ====

    // while (true) {
        snprintf(msg, 16, "Hello #%lu", (*counter)++);
        ESP_LOGI(TAG, "Sending: %s", msg);

        int16_t txState = radio->transmit(msg);

        // small delay to avoid SPI/I2C overlap
        vTaskDelay(pdMS_TO_TICKS(500));

        printf("TX Mode: %s\n", msg);

        if (txState == RADIOLIB_ERR_NONE) {
            ESP_LOGI(TAG, "Packet sent successfully!");
        } else {
            ESP_LOGE(TAG, "Transmit failed: %d", txState);
        }

        // Switch to RX for a short period to check for replies
        int16_t rxState;
        char rxBuf[64] = {0};
      rxState = radio->receive((uint8_t*)rxBuf, sizeof(rxBuf), 3000);
      vTaskDelay(pdMS_TO_TICKS(80));   // allow Vext and bus to settle

        if (rxState == RADIOLIB_ERR_NONE) {
            ESP_LOGI(TAG, "RX: %s", rxBuf);
            char info[32];
            float f_rssi = radio->getRSSI();
            *rssi = (int)f_rssi;
            snprintf(info, sizeof(info), "RSSI:%ddBm", *rssi);
            printf("RX OK!\n%s\n%s\n", rxBuf, info);
        } else if (rxState == RADIOLIB_ERR_RX_TIMEOUT) {
            ESP_LOGI(TAG, "RX Timeout");
        } else {
            ESP_LOGE(TAG, "RX Error:%d", rxState);
        }
    */

        // vTaskDelay(pdMS_TO_TICKS(3000));  // repeat every 3 s
    // }
}


