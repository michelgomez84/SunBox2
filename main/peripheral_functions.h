#ifndef PERIPHERAL_FUNCTIONS_H
#define PERIPHERAL_FUNCTIONS_H

#include "esp_err.h" // Include relevant standard or IDF headers
#include "esp_event.h"
#include "sunbox.h"


#ifdef __cplusplus
extern "C" {
#endif

/*-------------------------------------------------------------------------
------- Internal Battery Functions
-------------------------------------------------------------------------*/

/**
 * @brief Read internal battery voltage
 * @return Internal batery voltage
 */
float read_int_bat_voltage(void);

/**
 * @brief Read charge state from internal battery charging IC
 * @return HIGH if charging, LOW if not charging (Inverted state of CHRG pin)
 */
int read_int_bat_chrg_state(void);

/**
 * @brief Read charge termination state from internal battery charging IC
 * @return HIGH if charge has been terminated, LOW if not (Inverted state of STBY pin)
 */
int read_int_bat_stby_state(void);

/**
 * @brief Read temperature of internal battery via thermistor
 * @return Temperature of internal battery in F
 */
float read_int_bat_temp(void);

/*-------------------------------------------------------------------------
------- External Battery Functions
-------------------------------------------------------------------------*/

/*-------------------------------------------------------------------------
------- Drawer Latch Functions
-------------------------------------------------------------------------*/
bool rfid_validate_pin(uint8_t*);
// void latch_open();

/*-------------------------------------------------------------------------
------- Buzzer Functions
-------------------------------------------------------------------------*/

/*-------------------------------------------------------------------------
------- ePaper Functions
-------------------------------------------------------------------------*/

void ePaper_dowork(sunbox_t* sunbox);
void ePaper_init(sunbox_t *sunbox);

void mqtt_event_handler(void *handler_args, esp_event_base_t event_base, int32_t event_id, void *event_data);


/*-------------------------------------------------------------------------
------- RFID Functions
-------------------------------------------------------------------------*/




#ifdef __cplusplus
}
#endif

#endif