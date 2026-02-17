
#include "sunbox.h"
#include <stdio.h>
#include <string.h>
#include "esp_mac.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "gpio_config.h"

#include "cJSON.h"
#include "qrcodegen.h"
#include "time.h"
#include "mqtt_client.h"
#include "fonts.h"
#include "GUI_Paint.h"
#include "EPD_4in2_V2.h"
#include "esp_timer.h"
#include "esp_spiffs.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"



const char* locked_strings[NUM_LOCKED_STRINGS] = {"locked", "unlocked"};
const char* state_tags[NUM_SUBSTATES] = {"desired", "reported", "actual"};

int parseJson(sunbox_t *out, const char *json_raw, int in_len)
{
    int status;
    const cJSON *state = NULL;
    const cJSON *substate = NULL;
    const cJSON *lockerStatus = NULL;
    const cJSON *code = NULL;
    const cJSON *pin = NULL;
    const cJSON *validUntil = NULL;
    cJSON *root = cJSON_ParseWithLength(json_raw, in_len);
    if( root == NULL )
    {
        printf("ERROR: parseJson failed\n");
        status = -1;
        goto parseJson_end;
    }

    state = cJSON_GetObjectItemCaseSensitive(root, "state");
    substate = cJSON_GetObjectItemCaseSensitive(state, state_tags[DESIRED]);
    lockerStatus = cJSON_GetObjectItemCaseSensitive(substate, "lockerStatus");
    code = cJSON_GetObjectItemCaseSensitive(substate, "code");
    pin = cJSON_GetObjectItemCaseSensitive(code, "pin");
    validUntil = cJSON_GetObjectItemCaseSensitive(code, "validUntil");

    if( cJSON_IsString(lockerStatus) && (lockerStatus->valuestring != NULL) )
    {
        if( !strncmp(lockerStatus->valuestring, "locked", 6) )
            out->state[DESIRED].isLocked = true;
        else
            out->state[DESIRED].isLocked = false;
    }
    else
    {
        // printf("Parse error in lockerStatus\n");
    }

    if( cJSON_IsString(pin) && (pin->valuestring != NULL) )
    {
        strncpy(out->state[DESIRED].pin, pin->valuestring, PIN_MAX_LEN);
        out->state[DESIRED].pin[PIN_MAX_LEN] = '\0';
    }
    else
    {
        // printf("Parse error in pin\n");
    }

    if( cJSON_IsString(validUntil) && (validUntil->valuestring != NULL) )
    {
        struct tm tm;
        sscanf(validUntil->valuestring, "%d-%d-%dT%d:%d:%d.%*dZ", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        tm.tm_isdst = 0;
        out->state[DESIRED].valid_until = mktime(&tm);
    }
    else
    {
        // printf("Parse error in validUntil\n");
    }

parseJson_end:
    cJSON_Delete(root);
    return status;
}

int build_json_string(const sunbox_t *sunbox, char *json_out, int json_buffer_len)
{
    int ret = -1;
    char buff[80];
    cJSON *root;
    cJSON *state = NULL;
    cJSON *reported = NULL;
    cJSON *lockerStatus = NULL;
    cJSON *code = NULL;
    cJSON *pin = NULL;
    cJSON *validUntil = NULL;
    cJSON *batteryLevel = NULL;
    time_t time = (time_t)sunbox->state[REPORTED].valid_until;
    struct tm *tm;
    cJSON *desired = NULL;
    cJSON *desired_locked = NULL;


    root = cJSON_CreateObject();
    if( !root ) goto build_json_cleanup;

    state = cJSON_CreateObject();
    reported = cJSON_CreateObject();

    if( sunbox->state[REPORTED].isLocked )
        lockerStatus = cJSON_CreateString( locked_strings[LOCKED] );
    else
        lockerStatus = cJSON_CreateString( locked_strings[UNLOCKED] );
    cJSON_AddItemToObject(reported, "lockerStatus", lockerStatus);
    

    code = cJSON_CreateObject();
    sprintf(buff, "%s", sunbox->state[REPORTED].pin);
    pin = cJSON_CreateString( buff );
    cJSON_AddItemToObject(code, "pin", pin);

    tm = gmtime(&time);
    printf("raw time values: year %04d, mon: %02d, mday: %02d, hr: %02d, min:%02d, sec: %02d\n", tm->tm_year, tm->tm_mon, tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    sprintf(buff, "%04d-%02d-%02dT%02d:%02d:%02d.000Z", (tm->tm_year+1900), (tm->tm_mon+1), tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    validUntil = cJSON_CreateString( buff );
    cJSON_AddItemToObject(code, "validUntil", validUntil);

    cJSON_AddItemToObject(reported, "code", code);

    sprintf(buff, "%d", sunbox->state[REPORTED].batteryLevel);
    batteryLevel = cJSON_CreateString(buff);
    cJSON_AddItemToObject(reported, "batteryLevel", batteryLevel);

    cJSON_AddItemToObject(state, "reported", reported);
    
    if( !sunbox->state[ACTUAL].isLocked )
    {
        // add push for DESIRED locked
        desired = cJSON_CreateObject();
        desired_locked = cJSON_CreateString( locked_strings[LOCKED] );
        cJSON_AddItemToObject(desired, "lockerStatus", desired_locked);
        cJSON_AddItemToObject(state, "desired", desired);
    }

    cJSON_AddItemToObject(root, "state", state);

    if( cJSON_PrintPreallocated(root, json_out, json_buffer_len, 0) )
    {
        ret = 0;
    }
    else
    {
        ret = -1;
    }

build_json_cleanup:
    cJSON_Delete(root);
    return ret;
}

int parseCerts(sunbox_t *sunbox, const char *topic, int topic_len, const char *data, int data_len)
{
    FILE *f = NULL;
    uint8_t id_len = strnlen(sunbox->cfg.unit_id, MAX_ID_LEN);

    // serialization topics will be in the format "/UNIT_ID/get/[cert]"
    // so, start looking at position 1+{id_len}+1+3+1 => id_len+6
    topic += id_len + 6;
    topic_len -= (id_len + 6);
    if( !strncmp(topic, SERIALIZATION_TOPIC_CA, topic_len) )
    {
        printf("opening CA file for writing\n");
        f = fopen(FILE_CA, "w");
    }
    if( !strncmp(topic, SERIALIZATION_TOPIC_CERT, topic_len) )
    {
        printf("opening Cert file for writing\n");
        f = fopen(FILE_CERT, "w");
    }
    if( !strncmp(topic, SERIALIZATION_TOPIC_KEY, topic_len) )
    {
        printf("opening Private Key file for writing\n");
        f = fopen(FILE_KEY, "w");
    }
    if( !strncmp(topic, SERIALIZATION_TOPIC_CFG, topic_len) )
    {
        // copy sunbox->mqtt_client id & wifi credentials into cfg struct and save
        char cpy[128];
        strncpy(cpy, data, sizeof(cpy));
        cpy[data_len] = '\0';

        char *p = strtok(cpy, "\n");
        strncpy(sunbox->cfg.unit_id, p, sizeof(sunbox->cfg.unit_id));
        printf("new sunbox->mqtt_client ID: %s\n", sunbox->cfg.unit_id);

        p = strtok(NULL,"\n");
        strncpy(sunbox->cfg.wifi_ssid, p, sizeof(sunbox->cfg.wifi_ssid));
        printf("new ssid: %s\n",sunbox->cfg.wifi_ssid);

        p = strtok(NULL,"\n");
        strncpy(sunbox->cfg.wifi_pw, p, sizeof(sunbox->cfg.wifi_pw));
        printf("new pw: %s\n",sunbox->cfg.wifi_pw);

        int bytes = sunbox_cfg_save(sunbox);
        if(bytes > 0)
            sunbox->wifi_credentials = true;
        return bytes;
    }
    
    if(!f)
    {
        printf("ERROR: Could not open file for writing\n");
        return -1;
    }

    int bytes = fwrite(data, 1, data_len, f);
    fclose(f);

    printf("bytes written to file: %d\n", bytes);
    return bytes;
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    sunbox_t *sunbox = (sunbox_t*)handler_args;
    esp_mqtt_event_id_t id = (esp_mqtt_event_id_t)event_id;
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    const char* TAG = "mqtt handler";

    switch(id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        sunbox->mqtt_connected = true;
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
        else
        {
            parseJson(sunbox, event->data, event->data_len);
            // print_sunbox(sunbox);
        }
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            ESP_LOGI(TAG, "Last errno string (%s)", strerror(event->error_handle->esp_transport_sock_errno));
        }
        break;

    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;

    }
}

char* read_pem_file(const char* path)
{
    FILE *f = fopen(path, "r");
    if(!f)
    {
        printf("ERROR: Failed to open file %s for reading\n", path);
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    char *out = (char*)malloc(fsize+1);
    if(!out)
    {
        printf("ERROR: Failed to allocate memory for file %s (size %ld)\n", path, fsize);
        fclose(f);
        return NULL;
    }

    fread(out, 1, fsize, f);
    fclose(f);
    out[fsize] = '\0';

    return out;
}

void serialization_check(sunbox_t *sunbox)
{
    if(!sunbox->ca) sunbox->ca = read_pem_file(FILE_CA);
    if(!sunbox->cert) sunbox->cert = read_pem_file(FILE_CERT);
    if(!sunbox->private_key) sunbox->private_key = read_pem_file(FILE_KEY);

    if( !sunbox->ca || !sunbox->cert || !sunbox->private_key || !sunbox->wifi_credentials )
    {
        // printf("serialization check FAIL -- CA: %p, Cert: %p, Key: %p, Wifi: %d\n", sunbox->ca, sunbox->cert, sunbox->private_key, sunbox->wifi_credentials);
        sunbox->mqtt_serialized = false;
    }
    else
    {
        // printf("serialization check PASS -- CA: %p, Cert: %p, Key: %p, Wifi: %d\n", sunbox->ca, sunbox->cert, sunbox->private_key, sunbox->wifi_credentials);
        sunbox->mqtt_serialized = true;
    }
}

void mqtt_init(sunbox_t *sunbox)
{
    serialization_check(sunbox);
    esp_mqtt_client_config_t mqtt_cfg;

    if(!sunbox->mqtt_serialized)
    {
        // We are missing serialization, connect to local MQTT server and get files from there
        sunbox->mqtt_serialized = false;
        memset(&mqtt_cfg, 0, sizeof(mqtt_cfg));
        mqtt_cfg.broker.address.uri = SERIALIZATION_BROKER;
        mqtt_cfg.credentials.client_id = sunbox->cfg.unit_id;
        mqtt_cfg.session.keepalive = MQTT_KEEPALIVE_INTERVAL;
        mqtt_cfg.buffer.size = MQTT_BUFFER_SIZE;

        sunbox->mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
        esp_mqtt_client_register_event(sunbox->mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, sunbox);
        esp_mqtt_client_start(sunbox->mqtt_client);
    }
    else
    {
        printf("in mqtt_init(), but we are serialized\n");
        sunbox->mqtt_serialized = true;
        sunbox->mqtt_connected = false;
        sunbox->mqtt_subscribed = false;

        memset(&mqtt_cfg, 0, sizeof(mqtt_cfg));
        mqtt_cfg.broker.address.uri = "mqtts://a3cb73t1l9mlil-ats.iot.us-east-2.amazonaws.com:8883";
        mqtt_cfg.broker.verification.certificate = sunbox->ca;
        mqtt_cfg.broker.verification.certificate_len = 0;

        mqtt_cfg.credentials.client_id = sunbox->cfg.unit_id;
        mqtt_cfg.credentials.authentication.certificate = sunbox->cert;
        mqtt_cfg.credentials.authentication.certificate_len = 0;
        mqtt_cfg.credentials.authentication.key = sunbox->private_key;
        mqtt_cfg.credentials.authentication.key_len = 0;

        mqtt_cfg.session.keepalive = 60;
        sunbox->mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
        //esp_event_handler_instance_t instance_any_id;
        esp_mqtt_client_register_event(sunbox->mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, sunbox);
        esp_mqtt_client_start(sunbox->mqtt_client);
    }
    sunbox->mqtt_initialized = true;
}

void mqtt_deinit(sunbox_t *sunbox)
{
    printf("mqtt_deinit()\n");
    esp_mqtt_client_stop(sunbox->mqtt_client);
    esp_mqtt_client_unregister_event(sunbox->mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler);
    esp_mqtt_client_destroy(sunbox->mqtt_client);

    sunbox->mqtt_connected = false;
    sunbox->mqtt_subscribed = false;
    sunbox->mqtt_initialized = false;
}

// This thread is responsible for connecting to the AWS backend and reporting the state
// We do not actually make any changes to the state here -- that should be done in the master thread (main)
void mqtt_dowork(sunbox_t *sunbox)
{
    printf("mqtt worker function\n");
    char *TAG = "MQTT Worker Function";
    // char *json_buffer = (char*)malloc(1024);
    bool push_update = false;
    if(!sunbox->mqtt_initialized)
    {
        mqtt_init(sunbox);
        return;
    }

    if(!sunbox->mqtt_serialized)
    {

        // serialization loop
        if ( sunbox->ca && sunbox->cert && sunbox->private_key && sunbox->wifi_credentials )
        {
            // serialization complete
            mqtt_deinit(sunbox);
            sunbox->mqtt_serialized = true;
            return;
        }

        if( !sunbox->mqtt_connected )
        {
            // continue looping while wait for connection
            return;
        }
        else
        {
            // connected to serialization broker
            if( !sunbox->mqtt_subscribed )
            {
                sprintf(sunbox->mqtt_topic_buffer, "/%s/get/%s", sunbox->cfg.unit_id, SERIALIZATION_TOPIC_CA);
                esp_mqtt_client_subscribe_single(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, 0);

                sprintf(sunbox->mqtt_topic_buffer, "/%s/get/%s", sunbox->cfg.unit_id, SERIALIZATION_TOPIC_CERT);
                esp_mqtt_client_subscribe_single(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, 0);

                sprintf(sunbox->mqtt_topic_buffer, "/%s/get/%s", sunbox->cfg.unit_id, SERIALIZATION_TOPIC_KEY);
                esp_mqtt_client_subscribe_single(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, 0);

                sprintf(sunbox->mqtt_topic_buffer, "/%s/get/%s", sunbox->cfg.unit_id, SERIALIZATION_TOPIC_CFG);
                esp_mqtt_client_subscribe_single(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, 0);

                return;
            }
            else
            {
                sprintf(sunbox->mqtt_topic_buffer, "/%s/get", sunbox->cfg.unit_id);
                if( !sunbox->wifi_credentials )
                {
                    printf("requesting wifi credentials\n");
                    esp_mqtt_client_publish(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, SERIALIZATION_TOPIC_CFG, 0, 0, 0);
                    return;
                }
                if( !sunbox->ca )
                {
                    printf("requesting new CA\n");
                    esp_mqtt_client_publish(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, SERIALIZATION_TOPIC_CA, 0, 0, 0);
                    
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    sunbox->ca = read_pem_file(FILE_CA);
                    if(sunbox->ca) printf("new CA loaded!\n");
                    return;
                }
                if( !sunbox->cert )
                {
                    printf("requesting new Cert\n");
                    esp_mqtt_client_publish(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, SERIALIZATION_TOPIC_CERT, 0, 0, 0);
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    sunbox->cert = read_pem_file(FILE_CERT);
                    if(sunbox->cert) printf("new Cert loaded!\n");
                    return;
                }
                if( !sunbox->private_key )
                {
                    printf("requesting new Private Key\n");
                    esp_mqtt_client_publish(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, SERIALIZATION_TOPIC_KEY, 0, 0, 0);
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    sunbox->private_key = read_pem_file(FILE_KEY);
                    if(sunbox->private_key) printf("new Private Key loaded!\n");
                    return;
                }
            }
        }
    }
    else
    {
        // serialized, main loop
        if( !sunbox->mqtt_connected )
        {
            // wait for connected to continue, but set push flag to update state on connected
            push_update = true;
            sunbox->mqtt_state_stale = true;
            return;
        }
        
        if( !sunbox->mqtt_subscribed )
        {
            // connected but not subscribed
            snprintf(sunbox->mqtt_topic_buffer, sizeof(sunbox->mqtt_topic_buffer), "$aws/things/%s/shadow/update/accepted", sunbox->cfg.unit_id);
            esp_mqtt_client_subscribe_single(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, 0);
            snprintf(sunbox->mqtt_topic_buffer, sizeof(sunbox->mqtt_topic_buffer), "$aws/things/%s/shadow/get/accepted", sunbox->cfg.unit_id);
            esp_mqtt_client_subscribe_single(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, 0);
            return;
        }
        if( sunbox->mqtt_state_stale )
        {
            snprintf(sunbox->mqtt_topic_buffer, sizeof(sunbox->mqtt_topic_buffer), "$aws/things/%s/shadow/get", sunbox->cfg.unit_id);
            esp_mqtt_client_publish(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, NULL, 0, MQTT_QOS_LEVEL, 0);
            sunbox->mqtt_state_stale = false;
            return;
        }

        // ***** connected and subscribed *****
        if(sunbox->test_mode)
            print_sunbox(sunbox);

        // for each member of the state, make sure the REPORTED matches the ACTUAL
        if( sunbox->state[ACTUAL].isLocked != sunbox->state[REPORTED].isLocked )
        {
            printf("locked status changed.  New status: %d\n", sunbox->state[ACTUAL].isLocked);
            sunbox->state[REPORTED].isLocked = sunbox->state[ACTUAL].isLocked;
            push_update = true;
        }
        if( (sunbox->state[ACTUAL].batteryLevel > sunbox->state[REPORTED].batteryLevel) ? 
            ((sunbox->state[ACTUAL].batteryLevel - sunbox->state[REPORTED].batteryLevel) >= AWS_BATTERY_UPDATE_THRESHOLD) :
            ((sunbox->state[REPORTED].batteryLevel - sunbox->state[ACTUAL].batteryLevel) >= AWS_BATTERY_UPDATE_THRESHOLD) )
        {
            printf("battery level changed.  New battery: %d\n", sunbox->state[ACTUAL].batteryLevel);
            sunbox->state[REPORTED].batteryLevel = sunbox->state[ACTUAL].batteryLevel;
            push_update = true;
        }
        if( strncmp( sunbox->state[ACTUAL].pin, sunbox->state[REPORTED].pin, PIN_MAX_LEN) )
        {
            printf("pin changed.  New pin: %s\n", sunbox->state[ACTUAL].pin);
            strncpy( sunbox->state[REPORTED].pin, sunbox->state[ACTUAL].pin, PIN_MAX_LEN );
            sunbox->state[REPORTED].pin[PIN_MAX_LEN] = '\0'; // make sure it is NULL terminated
            push_update = true;
        }
        if( sunbox->state[ACTUAL].valid_until != sunbox->state[REPORTED].valid_until )
        {
            printf("pin valid date changed.  New valid date: %ld\n", sunbox->state[ACTUAL].valid_until);
            sunbox->state[REPORTED].valid_until = sunbox->state[ACTUAL].valid_until;
            push_update = true;
        }

        // if any status changed, push the update
        if(push_update)
        {
            build_json_string(sunbox, sunbox->json_parser_buffer, sizeof(sunbox->json_parser_buffer));
            snprintf(sunbox->mqtt_topic_buffer, sizeof(sunbox->mqtt_topic_buffer), "$aws/things/%s/shadow/update", sunbox->cfg.unit_id);
            int msg_id = esp_mqtt_client_publish(sunbox->mqtt_client, sunbox->mqtt_topic_buffer, sunbox->json_parser_buffer, 0, MQTT_QOS_LEVEL, 0);
            ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
            push_update = false;
        }
    }
}

// Responsibility for changing the ACTUAL state of the device falls here
void sunbox_update_state(sunbox_t *sunbox, uint32_t time_lapsed)
{
    if( sunbox->lock_cooldown )
    {
        printf("lock cooldown: %ld\n", sunbox->lock_cooldown);
        sunbox->lock_cooldown = (sunbox->lock_cooldown > time_lapsed) ? (sunbox->lock_cooldown - time_lapsed) : (0);
    }

    if( sunbox->state[ACTUAL].isLocked && !sunbox->state[DESIRED].isLocked )
    {
        if( sunbox->unlocking > time_lapsed )
        {
            // still in unlock cycle
            xSemaphoreTake(sunbox->mutex, portMAX_DELAY);
            sunbox->unlocking -= time_lapsed;
            xSemaphoreGive(sunbox->mutex);
        }
        else if( sunbox->unlocking )
        {
            printf("\n\n*** unlock cycle finished\n");
            xSemaphoreTake(sunbox->mutex, portMAX_DELAY);
            sunbox->lock_cooldown = LATCH_OPEN_COOLDOWN_MS;
            gpio_set_level(LATCH_CTRL_PIN, 0);
            sunbox->unlocking = 0;

            // set DERSIRED state to locked, to prevent automatic unlock when the door is manually closed
            sunbox->state[DESIRED].isLocked = true;
            xSemaphoreGive(sunbox->mutex);
        }
        else
        {
            // unlock cycle not yet started
            if( !sunbox->lock_cooldown )
            {
                printf("\n\n*** starting unlock cycle\n");
                sunbox->unlocking = LATCH_OPEN_CYCLE_TIME_MS;
                gpio_set_level(LATCH_CTRL_PIN, 1);
            }
        }
    }

    if( strncmp( sunbox->state[ACTUAL].pin, sunbox->state[DESIRED].pin, PIN_MAX_LEN) )
    {
        strncpy( sunbox->state[ACTUAL].pin, sunbox->state[DESIRED].pin, PIN_MAX_LEN );
        sunbox->state[ACTUAL].pin[PIN_MAX_LEN] = '\0'; // make sure it is NULL terminated
    }

    if( sunbox->state[ACTUAL].valid_until != sunbox->state[DESIRED].valid_until )
    {
        sunbox->state[ACTUAL].valid_until = sunbox->state[DESIRED].valid_until;
    }

    // ignore DESIRED batteryLevel, that is a read-only value... The backend cannot influence it
}

void print_sunbox(sunbox_t *sunbox)
{
    printf("\n\nLockbox state:\n");
    for(int i = 0; i < 3; i++)
    {
        printf("\t%s: \n", state_tags[i]);
        printf("\t\tisLocked: %d, pin: %s, validUntil: %ld, batteryLevel: %d\n", sunbox->state[i].isLocked, sunbox->state[i].pin, sunbox->state[i].valid_until, sunbox->state[i].batteryLevel);
    }
}

void sunbox_cfg_default(sunbox_t *sunbox)
{
    remove(FILE_CFG);
    memset(&sunbox->cfg, 0, sizeof(sunbox->cfg));
    sunbox->cfg.version = SUNBOX_CFG_VERSION;

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(sunbox->cfg.unit_id, sizeof(sunbox->cfg.unit_id), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    snprintf(sunbox->cfg.wifi_ssid, sizeof(sunbox->cfg.wifi_ssid), DEFAULT_WIFI_SSID);
    snprintf(sunbox->cfg.wifi_pw, sizeof(sunbox->cfg.wifi_pw), DEFAULT_WIFI_PASS);
}

int sunbox_cfg_save(sunbox_t *sunbox)
{
    remove(FILE_CFG);
    FILE *f = fopen(FILE_CFG, "wb");
    if(!f)
    {
        printf("ERROR: unable to open cfg file for writing\n");
        return -1;
    }

    int bytes = fwrite(&sunbox->cfg, 1, sizeof(sunbox->cfg), f);
    fclose(f);
    
    printf("%d bytes written to CFG file\n", bytes);
    return bytes;
}

void spiffs_setup()
{
    esp_vfs_spiffs_conf_t ffs_conf = 
    {
        .base_path = "",
        .partition_label = "storage",
        .max_files = 5,
        .format_if_mount_failed = true,
    };

    esp_err_t err = esp_vfs_spiffs_register(&ffs_conf);

    if( err != ESP_OK )
    {
        // ToDo: Handle SPIFFS unable to initialize
        printf("ERROR with SPIFFS: %d\n", err);
        return;
    }

    printf("SPIFFS mounted successfully\n");
}

void sunbox_init(sunbox_t *sunbox)
{
    spiffs_setup();

    memset(sunbox, 0, sizeof(*sunbox));

    // Set desired lock state to true to prevent automatic unlock on a reboot
    sunbox->state[DESIRED].isLocked = true;

    sunbox->test_mode = TEST_MODE;
    sunbox->mutex = xSemaphoreCreateMutex();
    sunbox->redraw_screen = true;


    // try to open CFG file
    FILE *f = fopen(FILE_CFG, "rb");
    if(f)
    {
        fseek(f, 0, SEEK_END);
        long fsize = ftell(f);
        fseek(f, 0, SEEK_SET);

        if( fsize != sizeof(sunbox->cfg) )
        {
            printf("ERROR: cfg file size does not match cfg struct.  Read %ld, expected %d\n", fsize, sizeof(sunbox->cfg));
            sunbox_cfg_default(sunbox);
            sunbox_cfg_save(sunbox);
            return;
        }

        // Load credentials from CFG file
        fread( (uint8_t*)&sunbox->cfg, 1, sizeof(sunbox->cfg), f);
        fclose(f);

        // validate credentials
        if( sunbox->cfg.version != SUNBOX_CFG_VERSION )
        {
            printf("ERROR: Version mismatch on CFG file.  Read %d, expected %d\n", sunbox->cfg.version, SUNBOX_CFG_VERSION);
            sunbox_cfg_default(sunbox);
            return;
        }

        // credentials are good, set flag
        sunbox->wifi_credentials = true;
    }
    else
    {
        // CFG not found, go with defaults
        printf("No CFG file, loading defaults for serialization...\n");
        sunbox_cfg_default(sunbox);
        return;
    }
}






