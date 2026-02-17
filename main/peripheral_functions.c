#include "peripheral_functions.h"

#include "esp_log.h"
#include "gpio_config.h"
#include <stdio.h>
#include "driver/gpio.h"
#include "qrcodegen.h"
#include "EPD_4in2_V2.h"
#include "GUI_Paint.h"
#include "cJSON.h"
#include "mqtt_client.h"
#include "time.h"
#include "sunbox.h"
#include "EPD_4in2_V2.h"
#include "wifi.h"
#include "radiolib_driver.h"


/*-------------------------------------------------------------------------
------- Internal Battery Functions
-------------------------------------------------------------------------*/

float read_int_bat_voltage(void) {
    float int_bat_adc_voltage = analog_read(VBAT_PIN);
    float int_bat_voltage = int_bat_adc_voltage * 1.40243902; // Mutiply by inverse voltage divider transfer function
    
    return int_bat_voltage;
}

int read_int_bat_chrg_state(void) {
    int int_bat_chrg_pin_state = gpio_get_level(INT_CHRG_CHRG_PIN);

    return !int_bat_chrg_pin_state; // Return inverse of state for readibility
}

int read_int_bat_stby_state(void) {
    int int_bat_stby_pin_state = gpio_get_level(INT_CHRG_STBY_PIN);

    return !int_bat_stby_pin_state; // Return inverse of state for readibility
}

float read_int_bat_temp(void) {
    float thermistor_voltage = analog_read(THERMISTOR_PIN);
    float thermistor_resistance = (thermistor_voltage + 100000) / (3.3 - thermistor_voltage);
    float thermistor_temp = thermistor_resistance * 0.1; // NEED ACTUAL ALGORITHM FROM MATT

    return thermistor_temp;
}

/*-------------------------------------------------------------------------
------- External Battery Functions
-------------------------------------------------------------------------*/

/*-------------------------------------------------------------------------
------- Drawer Latch Functions
-------------------------------------------------------------------------*/

bool rfid_validate_pin(uint8_t* buf)
{
    // ToDo: pin validation
    return true;
}

// void latch_open()
// {
//     gpio_set_level(LATCH_CTRL_PIN, 1);
//     vTaskDelay(pdMS_TO_TICKS(5000));
//     gpio_set_level(LATCH_CTRL_PIN, 0);
// }

/*-------------------------------------------------------------------------
------- Buzzer Functions
-------------------------------------------------------------------------*/

/*-------------------------------------------------------------------------
------- ePaper Functions
-------------------------------------------------------------------------*/

void qr_to_frame_buffer(const uint8_t *qrcode, uint8_t module_size, uint16_t x_offset, uint16_t y_offset )
{
    uint8_t qrsize = qrcodegen_getSize(qrcode);

    if( ((qrsize*module_size + x_offset) > EPD_4IN2_V2_WIDTH) || ((qrsize*module_size + y_offset) > EPD_4IN2_V2_HEIGHT) )
    {
        printf("qr of size %d with module size (%d) too big for location (%d,%d)!", qrsize, module_size, x_offset, y_offset);
        return;
    }

    for(uint8_t x = 0; x < qrsize; x++)
    {
        for(uint8_t y = 0; y < qrsize; y++)
        {
            char color = qrcodegen_getModule(qrcode, x, y);
            for(uint8_t m_y = 0; m_y < module_size; m_y++)
            {
                for(uint8_t m_x = 0; m_x < module_size; m_x++)
                {
                    Paint_SetPixel(x*module_size + x_offset + m_x, y*module_size + y_offset + m_y, !color);
                }
            }
        }
    }
}

void ePaper_draw(sunbox_t *sunbox)
{
    if( sunbox->deep_sleep )
    {
        EPD_4IN2_V2_Init_Fast(Seconds_1_5S);
        sunbox->deep_sleep = false;
    }

    // Draw the frame buffer to the screen and put display to sleep
    EPD_4IN2_V2_Display_Fast(sunbox->frame_buffer);
}

void ePaper_sleep(sunbox_t *sunbox)
{
    EPD_4IN2_V2_Sleep();
    sunbox->deep_sleep = true;
}

void ePaper_init(sunbox_t *sunbox)
{
    DEV_Module_Init();
    EPD_4IN2_V2_Init_Fast(Seconds_1_5S);
    Paint_NewImage(sunbox->frame_buffer, 400, 300, 0, WHITE);
}

void ePaper_dowork(sunbox_t* sunbox)
{
    sFONT* fonts[5] = {&Font8, &Font12, &Font16, &Font20, &Font24};

    // Engineering test mode
    if(sunbox->test_mode)
    {
        printf("Test Mode, draw device status to dispaly...\n");
        Paint_SelectImage(sunbox->frame_buffer);
        Paint_Clear(WHITE);

        uint8_t x = 0;
        uint8_t y = 0;
        uint8_t font = 2;

        // center of circle (visible area)
        uint8_t cx = 200;
        // uint8_t cy = 150;
        // uint8_t cr = 150;
        // Paint_DrawCircle(cx, cy, cr, WHITE, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);

        uint8_t test_text_forground = BLACK;
        uint8_t test_text_background = WHITE;
        // #undef WHITE
        // #define WHITE 0
        // #undef BLACK
        // #define BLACK 0xff

        sprintf(sunbox->string_buffer, "Temp: %02.1f", sunbox->adc_thermistor_value);
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        y = 24;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "Locked: %d", sunbox->state[ACTUAL].isLocked);
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "BattV: %01.2f", sunbox->adc_vbat);
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "Ext Bat: %d", (sunbox->stdby_pin == 0 || sunbox->chrg_pin == 0) );
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "Charging: %d", (sunbox->chrg_pin == 0 && sunbox->stdby_pin == 1) );
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;


        sprintf(sunbox->string_buffer, "Chrg Cur: %d", sunbox->adc_ext_charge_current);
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "SSID: %s", sunbox->cfg.wifi_ssid);
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "IP: %d.%d.%d.%d", (uint8_t)((sunbox->ip & 0xFF000000) >> 24), (uint8_t)((sunbox->ip & 0x00FF0000) >> 16), (uint8_t)((sunbox->ip & 0x0000FF00) >> 8), (uint8_t)((sunbox->ip & 0x000000FF) >> 0) );
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        update_rssi(sunbox);
        sprintf(sunbox->string_buffer, "WiFi Sig: %d", sunbox->wifi_rssi );
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        sprintf(sunbox->string_buffer, "LoRa Sig: %d", sunbox->lora_sig );
        x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
        Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], test_text_forground, test_text_background);
        y += fonts[font]->Height;

        
        // for(int i = 0; i<NUM_SUBSTATES; i++)
        // {
        //     sprintf(sunbox->string_buffer, "%s: ", state_tags[i]);
        //     Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], WHITE, BLACK);
        //     y += fonts[font]->Height;

        //     sprintf(sunbox->string_buffer, "  isLocked: %d, pin: %s", sunbox->state[i].isLocked, sunbox->state[i].pin);
        //     Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], WHITE, BLACK);
        //     y += fonts[font]->Height;

        //     sprintf(sunbox->string_buffer, "  validUntil: %ld, batteryLevel: %d", sunbox->state[i].valid_until, sunbox->state[i].batteryLevel);
        //     Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], WHITE, BLACK);
        //     y += fonts[font]->Height;
        // }

        // printf("ip: %ld\n", sunbox->ip);
        // sprintf(sunbox->string_buffer, "SSID: %s, IP: %d.%d.%d.%d", sunbox->cfg.wifi_ssid, (uint8_t)((sunbox->ip & 0xFF000000) >> 24), (uint8_t)((sunbox->ip & 0x00FF0000) >> 16), (uint8_t)((sunbox->ip & 0x0000FF00) >> 8), (uint8_t)((sunbox->ip & 0x000000FF) >> 0) );
        // Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], WHITE, BLACK);
        // y += fonts[font]->Height;

        // Done writting to buffer, draw the image
        ePaper_draw(sunbox);
        return;
    }

    // Production mode
    if( sunbox->redraw_screen )
    {
        // We need to refresh the screen -- first draw to the frame buffer
        if( sunbox->reservation.name )
        {
            // Reservation is active
            Paint_SelectImage(sunbox->frame_buffer);
            Paint_Clear(WHITE);

            // ToDo: Draw screen for active reservation
            uint8_t x = 100;
            uint8_t y = 100;
            uint8_t font = 4;

            sprintf(sunbox->string_buffer, "NYI");
            Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], BLACK, WHITE);
        }
        else
        {
            // No reservation -- show idle screen
            Paint_SelectImage(sunbox->frame_buffer);
            Paint_Clear(WHITE);

            // Generate QR code for reservation website
            // ToDo: get actual URL for reservation QR code
            sprintf(sunbox->string_buffer, "QR test text");
            qrcodegen_encodeText(sunbox->string_buffer, sunbox->tempBuffer, sunbox->qrcode, qrcodegen_Ecc_QUARTILE, QR_VERSION_MIN, QR_VERSION_MAX, qrcodegen_Mask_0, false);
         
            // center of circle (visible area)
            uint8_t cx = 400-150;
            uint8_t cy = 150;
            uint8_t cr = 150;
            Paint_DrawCircle(cx, cy, cr, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);

            // Draw the QR code
            uint8_t module_size = 6;
            uint8_t qr_num_pixels = sunbox->qrcode[0] * module_size;
            qr_to_frame_buffer(sunbox->qrcode, module_size, cx - qr_num_pixels / 2, cy - qr_num_pixels / 2);

            uint8_t font = 2;
            sprintf(sunbox->string_buffer, "scan to");
            uint8_t x = cx - strlen(sunbox->string_buffer) * fonts[font]->Width / 2;
            uint8_t y = cy - qr_num_pixels/2 - fonts[font]->Height - fonts[font]->Height / 2;
            Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], BLACK, WHITE);

            sprintf(sunbox->string_buffer, "reserve");
            y = cy + qr_num_pixels/2 + fonts[font]->Height / 2;
            Paint_DrawString_EN(x, y, sunbox->string_buffer, fonts[font], BLACK, WHITE);
        }

        // Done drawing to the frame buffer, now refresh the actual screen
        ePaper_draw(sunbox);

        // We shouldn't need to update the screen again for a while, put display to sleep to save energy
        ePaper_sleep(sunbox);
    }
}


void mqtt_event_handler(void *handler_args, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    sunbox_t *sunbox = (sunbox_t*)handler_args;
    esp_mqtt_event_id_t id = (esp_mqtt_event_id_t)event_id;
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    // esp_mqtt_client_handle_t client = event->client;
    // int msg_id;
    // int len;
    const char* TAG = "MQTT Event Handler";

    switch(id)
    {
    case MQTT_EVENT_CONNECTED:
        sunbox->mqtt_connected = true;
        

        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        // msg_id = esp_mqtt_client_publish(client, "/topic/qos1", "data_3", 0, 1, 0);
        // ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);

        // msg_id = esp_mqtt_client_subscribe(client, "/topic/qos0", 0);
        // ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        // msg_id = esp_mqtt_client_subscribe(client, "/topic/qos1", 1);
        // ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        // msg_id = esp_mqtt_client_unsubscribe(client, "/topic/qos1");
        // ESP_LOGI(TAG, "sent unsubscribe successful, msg_id=%d", msg_id);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        sunbox->mqtt_connected = false;
        sunbox->mqtt_subscribed = false;
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        sunbox->mqtt_subscribed = true;
        break;

    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
        sunbox->mqtt_subscribed = false;
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "MQTT_EVENT_DATA");
        printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
        printf("DATA=%.*s\r\n", event->data_len, event->data);

        if( !sunbox->mqtt_serialized )
        {
            parseCerts(sunbox, event->topic, event->topic_len, event->data, event->data_len);
        }

        if( sunbox->mqtt_serialized )
        {
            parseJson(sunbox, event->data, event->data_len);
            print_sunbox(sunbox);
        }

        // len = snprintf(test_string, (event->data_len >= STR_BUFFER ? STR_BUFFER : event->data_len+1), event->data);
        // test_string[len] = 0;
        // gRxFlag = 1;
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            // log_error_if_nonzero("reported from esp-tls", event->error_handle->esp_tls_last_esp_err);
            // log_error_if_nonzero("reported from tls stack", event->error_handle->esp_tls_stack_err);
            // log_error_if_nonzero("captured as transport's socket errno",  event->error_handle->esp_transport_sock_errno);
            ESP_LOGI(TAG, "Last errno string (%s)", strerror(event->error_handle->esp_transport_sock_errno));
        }
        break;

    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;

    }
}


/*-------------------------------------------------------------------------
------- RFID Functions
-------------------------------------------------------------------------*/





