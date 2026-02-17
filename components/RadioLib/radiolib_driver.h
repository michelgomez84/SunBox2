#pragma once

typedef struct
{
    uint8_t RADIO_SCK;
    uint8_t RADIO_MISO;
    uint8_t RADIO_MOSI;
    uint8_t RADIO_NSS;
    uint8_t RADIO_IRQ;
    uint8_t RADIO_RST;
    uint8_t RADIO_GPIO;
} radiolib_pins_t;

bool radiolib_init(void **sunbox_radio, radiolib_pins_t pins);
void radiolib_dowork();

void lora_test(void *sunbox_radio, int *rssi, char *msg, uint8_t msg_len, uint32_t *counter);
