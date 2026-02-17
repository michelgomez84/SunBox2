#include "gpio_config.h"
#include <stdio.h>
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "sunbox.h"
#include "math.h"


void gpio_config_pins(void) {

    // Charger inputs:
    gpio_set_direction(INT_CHRG_CHRG_PIN, GPIO_MODE_INPUT);
    gpio_set_direction(INT_CHRG_STBY_PIN, GPIO_MODE_INPUT);

    // Latch controls:
    gpio_set_direction(LATCH_CTRL_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LATCH_CTRL_PIN, 0);
    gpio_set_direction(LATCH_SENSE_PIN, GPIO_MODE_INPUT);
    gpio_pullup_en(LATCH_SENSE_PIN);
    gpio_set_pull_mode(LATCH_SENSE_PIN, GPIO_PULLUP_ONLY);

    // External charger enable:
    gpio_set_direction(EXT_CHRG_CTRL_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(EXT_CHRG_CTRL_PIN, 0);

    // Buzzer:
    gpio_set_direction(BUZZER_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(BUZZER_PIN, 0);

    // Internal battery charger circuit:
    gpio_set_direction(INT_CHRG_CTRL_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(INT_CHRG_CTRL_PIN, 1);

    // 5V power enable
    gpio_set_direction(PWR_5V_SW_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(PWR_5V_SW_PIN, 1);

    // LoRa RS SW Pin (unused)
    gpio_set_direction(LoRa_RFSW_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LoRa_RFSW_PIN, 0);
}

void gpio_config_adc(sunbox_t *sunbox) {
    adc_unit_t unit;

    adc_oneshot_io_to_channel(THERMISTOR_PIN, &unit, &sunbox->adc_chan_thermistor);

    adc_oneshot_unit_init_cfg_t init_config =
    {
        .unit_id = unit,
        .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
    };
    adc_oneshot_new_unit(&init_config, &sunbox->adc_unit_handle);

    adc_oneshot_chan_cfg_t config = 
    {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_oneshot_config_channel(sunbox->adc_unit_handle, sunbox->adc_chan_thermistor, &config);

    adc_cali_curve_fitting_config_t cali_config =
    {
        .unit_id = unit,
        .chan = sunbox->adc_chan_thermistor,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_cali_create_scheme_curve_fitting(&cali_config, &sunbox->adc_cali_thermistor);


    adc_oneshot_io_to_channel(EXT_CHRG_MEAS_PIN, &unit, &sunbox->adc_chan_ext_charge);
    adc_oneshot_config_channel(sunbox->adc_unit_handle, sunbox->adc_chan_ext_charge, &config);
    adc_cali_curve_fitting_config_t i_charge_cali_config =
    {
        .unit_id = unit,
        .chan = sunbox->adc_chan_ext_charge,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_cali_create_scheme_curve_fitting(&i_charge_cali_config, &sunbox->adc_cali_ext_charge);

    adc_oneshot_io_to_channel(VBAT_PIN, &unit, &sunbox->adc_chan_vb_measure);
    adc_oneshot_config_channel(sunbox->adc_unit_handle, sunbox->adc_chan_vb_measure, &config);
    adc_cali_curve_fitting_config_t vb_measure_cali_config =
    {
        .unit_id = unit,
        .chan = sunbox->adc_chan_vb_measure,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_cali_create_scheme_curve_fitting(&vb_measure_cali_config, &sunbox->adc_cali_vb_measure);

}

void gpio_read_all(sunbox_t *sunbox)
{
    // int adc_int_charge = 0;
    int adc_voltage = 0;
    int adc_vb_measure = 0;
    float temp = 0.0f, resist = 0.0f;

    // ----- Internal Battery Thermistor -----
    adc_oneshot_get_calibrated_result(sunbox->adc_unit_handle, sunbox->adc_cali_thermistor, sunbox->adc_chan_thermistor, &adc_voltage);
    // get R
    resist = (3.3 - (adc_voltage / 1000.0)) * THERMISTOR_RDIV / (adc_voltage / 1000.0);
    // convert R to Temp
    temp = 1.0 / ( (log(resist / THERMISTOR_R0) / THERMISTOR_BETA) + (1.0 / 298.0) );
    // K->C
    temp -= 273;
    // C->F
    temp = (temp * 9 / 5.0f) + 32;
    sunbox->adc_thermistor_value = temp;

    // internal charger
    adc_oneshot_get_calibrated_result(sunbox->adc_unit_handle, sunbox->adc_cali_ext_charge, sunbox->adc_chan_ext_charge, &sunbox->adc_ext_charge_current);

    // battery voltage
    adc_oneshot_get_calibrated_result(sunbox->adc_unit_handle, sunbox->adc_cali_vb_measure, sunbox->adc_chan_vb_measure, &adc_vb_measure);
        

        // read digital inputs:
        sunbox->chrg_pin = gpio_get_level((gpio_num_t)INT_CHRG_CHRG_PIN);
        sunbox->stdby_pin = gpio_get_level((gpio_num_t)INT_CHRG_STBY_PIN);

        // Read standard latch
        sunbox->state[ACTUAL].isLocked = !gpio_get_level((gpio_num_t)LATCH_SENSE_PIN); // Active Low

        // Algorithm for reading Camlock latch
        // if( !sunbox->unlocking )
        // {
        //     gpio_set_level(LATCH_CTRL_PIN, 1);
        //     vTaskDelay(pdMS_TO_TICKS(10));
        //     sunbox->state[ACTUAL].isLocked = !gpio_get_level((gpio_num_t)LATCH_SENSE_PIN); // Active Low
        //     gpio_set_level(LATCH_CTRL_PIN, 0);
        // }

        // calculate V_Bat from VB_Measure
        sunbox->adc_vbat = adc_vb_measure * (82.0f+33.0f) / 82.0f / 1000.0f;
        // Rough % estimate: linear from 4.2 = 100% to 3.2 = 0%
        sunbox->state[ACTUAL].batteryLevel = sunbox->adc_vbat * 100 - 320;

        printf("Thermistor: %0.1fF, CHRG: %d, STDBY: %d, Latch Sense: %d, I_CHRG: %d, VB_MEASURE: %0.2f\n", 
            temp, sunbox->chrg_pin, sunbox->stdby_pin, !sunbox->state[ACTUAL].isLocked, sunbox->adc_ext_charge_current, sunbox->adc_vbat);

}
