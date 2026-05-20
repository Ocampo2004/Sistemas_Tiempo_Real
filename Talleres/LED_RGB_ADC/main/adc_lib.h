#ifndef ADC_LIB_H
#define ADC_LIB_H

#include <stdint.h>
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"

// ===== TERMISTOR =====
#define R_FIXED 10000.0
#define BETA    3950.0
#define T0      298.15
#define R0      10000.0

typedef struct
{
    adc_oneshot_unit_handle_t adc_handle;
    adc_cali_handle_t cali_handle;

} adc_system_t;

// ===== INIT =====
void adc_init(adc_system_t *adc_system);

// ===== RAW =====
int adc_read_raw(adc_system_t *adc_system,
                 adc_channel_t channel);

// ===== VOLTAJE =====
float adc_read_voltage(adc_system_t *adc_system,
                       adc_channel_t channel);

// ===== PORCENTAJE =====
uint8_t adc_read_percentage(adc_system_t *adc_system,
                            adc_channel_t channel);

// ===== TEMPERATURA =====
float adc_read_temperature(adc_system_t *adc_system,
                           adc_channel_t channel);

#endif