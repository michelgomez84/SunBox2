#ifndef GPIO_CONFIG_H
#define GPIO_CONFIG_H

#include "esp_err.h" // Include relevant standard or IDF headers
#include "sunbox.h"

#ifdef __cplusplus
extern "C" {
#endif

// Engineering test mode -- set to 0 for production
#define TEST_MODE 1

#define THERMISTOR_BETA  3950
#define THERMISTOR_R0    100000
#define THERMISTOR_RDIV  100000


/*-------------------------------------------------------------------------
------- GPIO Definitions
-------------------------------------------------------------------------*/

// Basic power circuit pins
#define VBAT_PIN ((gpio_num_t)6) // ADC_CHANNEL_5
#define PWR_5V_SW_PIN ((gpio_num_t)4)
#define THERMISTOR_PIN ((gpio_num_t)5) // ADC_CHANNEL_4

// Internal battery charging pins
#define INT_CHRG_CTRL_PIN ((gpio_num_t)48)
#define INT_CHRG_STBY_PIN ((gpio_num_t)21)
#define INT_CHRG_CHRG_PIN ((gpio_num_t)47)

// External USB-C device charging pins
#define EXT_CHRG_CTRL_PIN ((gpio_num_t)45)
#define EXT_CHRG_MEAS_PIN ((gpio_num_t)7) // ADC_CHANNEL_6

// ePaper Display pins
#define DISP_DIN_PIN ((gpio_num_t)1)
#define DISP_CLK_PIN ((gpio_num_t)2)
#define DISP_BUSY_PIN ((gpio_num_t)39)
#define DISP_RST_PIN ((gpio_num_t)40)
#define DISP_DC_PIN ((gpio_num_t)41)
#define DISP_CS_PIN ((gpio_num_t)42)

// LoRa pins
#define LoRa_NSS_PIN ((gpio_num_t)3)
#define LoRa_SCK_PIN ((gpio_num_t)9)
#define LoRa_MOSI_PIN ((gpio_num_t)10)
#define LoRa_MISO_PIN ((gpio_num_t)11)
#define LoRa_RFSW_PIN ((gpio_num_t)12)
#define LoRa_BUSY_PIN ((gpio_num_t)13)
#define LoRa_DIO1_PIN ((gpio_num_t)14)
#define LoRa_RST_PIN ((gpio_num_t)46)

// Drawer latch pins
#define LATCH_SENSE_PIN ((gpio_num_t)35)
#define LATCH_CTRL_PIN ((gpio_num_t)36)

// RFID I2C pins
#define RFID_SCL_PIN ((gpio_num_t)37)
#define RFID_SDA_PIN ((gpio_num_t)38)

// Misc. peripheral pins
#define BUZZER_PIN ((gpio_num_t)8)

// Pin mask definitions for digital io configuration
#define DIN_PIN_MASK ((1ULL << INT_CHRG_CTRL_PIN) | (1ULL << INT_CHRG_STBY_PIN) | (1ULL << LATCH_SENSE_PIN))
#define DOUT_PIN_MASK ((1ULL << PWR_5V_SW_PIN) | (1ULL << INT_CHRG_CTRL_PIN) | (1ULL << EXT_CHRG_CTRL_PIN) | (1ULL << LATCH_CTRL_PIN) | (1ULL << BUZZER_PIN))

// ADC config definitions
#define ADC_UNIT (ADC_UNIT_1) // ADC1
#define ADC_BITWIDTH (ADC_BITWIDTH_12)   // 12-bit resolution (0-4095)
#define ADC_ATTEN (ADC_ATTEN_DB_12)  // ~3.3V full-scale voltage

/*-------------------------------------------------------------------------
------- GPIO Functions
-------------------------------------------------------------------------*/

/**
 * @brief Configure all digital GPIOs for intended use
 */
void gpio_config_pins(void);

/**
 * @brief Configure ADC for use
 */
void gpio_config_adc(sunbox_t*);

/**
 * @brief Read voltage from a specified ADC pin
 * @param adc_pin Pin number to read
 * @return Analog voltage (0-3.3V)
 */
float analog_read(uint8_t adc_pin);

/**
 * @brief Prints the current state of a specified GPIO
 */
void gpio_print_state(uint8_t gpio);

void gpio_read_all(sunbox_t*);

#ifdef __cplusplus
}
#endif

#endif