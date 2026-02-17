#pragma once

#include <inttypes.h>
#include <stdbool.h>
#include "qrcodegen.h"
// #include "MFRC522_I2C.h"

#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"


#ifdef __cplusplus
extern "C" {
#endif



#define DEFAULT_WIFI_SSID      "Bravo"
#define DEFAULT_WIFI_PASS      "KdoJPZDCTMduJiGo"
#define FILE_CFG   "/cfg"

#define SERIALIZATION_BROKER     "mqtt://192.168.1.145:1883"
#define SERIALIZATION_TOPIC_CA   "ca"
#define SERIALIZATION_TOPIC_CERT "cert"
#define SERIALIZATION_TOPIC_KEY  "key"
#define SERIALIZATION_TOPIC_CFG  "cfg"
#define FILE_CA                  "/ca.pem"
#define FILE_CERT                "/cert.pem"
#define FILE_KEY                 "/private_key.pem"
#define MQTT_KEEPALIVE_INTERVAL  60
#define MQTT_BUFFER_SIZE         2048
#define MQTT_QOS_LEVEL           0

#define AWS_BATTERY_UPDATE_THRESHOLD 10
#define LATCH_OPEN_CYCLE_TIME_MS 400
#define LATCH_OPEN_COOLDOWN_MS 4000

#define QR_VERSION_MIN 3
#define QR_VERSION_MAX 3


///////////////////// Structs /////////////////////
#define PIN_MAX_LEN 6
struct sunbox_state
{
    bool isLocked;
    char pin[PIN_MAX_LEN+1];
    uint32_t valid_until;
    uint8_t batteryLevel;
};

enum substates
{
    DESIRED = 0,
    REPORTED = 1,
    ACTUAL,
    NUM_SUBSTATES,
};

enum locked_state
{
    LOCKED,
    UNLOCKED,
    NUM_LOCKED_STRINGS,
};

#define MAX_ID_LEN 15
#define SUNBOX_CFG_VERSION 2
typedef struct
{
    uint8_t version;
    char unit_id[MAX_ID_LEN];
    char wifi_ssid[32];
    char wifi_pw[64];
} sunbox_config_t;

typedef struct
{
    char *name;
    uint32_t sunset;
    uint8_t water_temp;
} sunbox_reservation_t;

typedef struct
{
    bool test_mode;
    const char *ca;
    const char *cert;
    const char *private_key;
    
    SemaphoreHandle_t mutex;
    sunbox_config_t cfg;
    struct sunbox_state state[NUM_SUBSTATES];
    sunbox_reservation_t reservation;

    // lora
    int lora_sig;
    void* lora;

    // wifi
    bool wifi_credentials;
    uint32_t ip;
    int wifi_rssi;

    // mqtt
    bool mqtt_initialized;
    bool mqtt_connected;
    bool mqtt_subscribed;
    bool mqtt_serialized;
    bool mqtt_state_stale;
    esp_mqtt_client_handle_t mqtt_client;

    // ePaper
    bool deep_sleep;
    bool redraw_screen;

    // rfid & latch
    void* rfid;
    uint32_t unlocking;
    uint32_t lock_cooldown;

    // adc
    adc_oneshot_unit_handle_t adc_unit_handle;
    adc_channel_t adc_chan_thermistor;
    adc_cali_handle_t adc_cali_thermistor;
    adc_channel_t adc_chan_ext_charge;
    adc_cali_handle_t adc_cali_ext_charge;
    adc_channel_t adc_chan_vb_measure;
    adc_cali_handle_t adc_cali_vb_measure;
    int adc_ext_charge_current;
    float adc_vbat;
    float adc_thermistor_value;

    // power
    uint8_t chrg_pin;
    uint8_t stdby_pin;


    // buffers for text strings and the ePaper frame
    char string_buffer[128];
    char mqtt_topic_buffer[128];
    char json_parser_buffer[1024];
    uint8_t frame_buffer[15000];

    // buffers for QR Code generation
    uint8_t tempBuffer[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_VERSION_MAX)];
    uint8_t qrcode[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_VERSION_MAX)];


} sunbox_t;






///////////////////// Prototypes /////////////////////
extern const char* locked_strings[NUM_LOCKED_STRINGS];
extern const char* state_tags[NUM_SUBSTATES];

void print_sunbox(sunbox_t*);
void sunbox_init(sunbox_t*);
int sunbox_cfg_save(sunbox_t *sunbox);
int parseCerts(sunbox_t *sunbox, const char *topic, int topic_len, const char *data, int data_len);
char* read_pem_file(const char* path);
int build_json_string(const sunbox_t *sunbox, char *json_out, int json_buffer_len);
int parseJson(sunbox_t *out, const char *json_raw, int in_len);

void mqtt_init(sunbox_t*);
void mqtt_deinit(sunbox_t*);
void mqtt_dowork(sunbox_t*);
void sunbox_update_state(sunbox_t*,uint32_t);




#ifdef __cplusplus
}
#endif
