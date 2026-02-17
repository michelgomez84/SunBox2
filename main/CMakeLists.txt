idf_component_register (
    SRCS "wifi.c" "sunbox.c" "main.cpp" "peripheral_functions.c" "gpio_config.c"
    REQUIRES driver
    REQUIRES esp_adc RadioLib ePaper qr_gen rfid_scan json mqtt spiffs nvs_flash esp_wifi log
    INCLUDE_DIRS "."
)