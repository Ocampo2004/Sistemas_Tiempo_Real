#include "adc_lib.h"

#include <math.h>

#include "esp_err.h"
#include "esp_adc/adc_cali_scheme.h"

// ===== INIT =====
void adc_init(adc_system_t *adc_system)
{
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = ADC_UNIT_1,
    };

    ESP_ERROR_CHECK(
        adc_oneshot_new_unit(&init_config,
                             &adc_system->adc_handle));

    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    // ===== CONFIG CANAL 2 =====
    ESP_ERROR_CHECK(
        adc_oneshot_config_channel(adc_system->adc_handle,
                                   ADC_CHANNEL_2,
                                   &config));

    // ===== CONFIG CANAL 3 =====
    ESP_ERROR_CHECK(
        adc_oneshot_config_channel(adc_system->adc_handle,
                                   ADC_CHANNEL_3,
                                   &config));

    // ===== CALIBRACIÓN =====
    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    ESP_ERROR_CHECK(
        adc_cali_create_scheme_curve_fitting(
            &cali_config,
            &adc_system->cali_handle));
}

// ===== RAW =====
int adc_read_raw(adc_system_t *adc_system,
                 adc_channel_t channel)
{
    int adc_raw = 0;

    adc_oneshot_read(adc_system->adc_handle,
                     channel,
                     &adc_raw);

    return adc_raw;
}

// ===== VOLTAJE =====
float adc_read_voltage(adc_system_t *adc_system,
                       adc_channel_t channel)
{
    int adc_raw =
        adc_read_raw(adc_system,
                     channel);

    int voltage_mv = 0;

    adc_cali_raw_to_voltage(
        adc_system->cali_handle,
        adc_raw,
        &voltage_mv);

    return voltage_mv / 1000.0;
}

// ===== PORCENTAJE =====
uint8_t adc_read_percentage(adc_system_t *adc_system,
                            adc_channel_t channel)
{
    int adc_raw =
        adc_read_raw(adc_system,
                     channel);

    return (adc_raw * 100) / 4095;
}

// ===== TEMPERATURA =====
float adc_read_temperature(adc_system_t *adc_system,
                           adc_channel_t channel)
{
    float voltaje =
        adc_read_voltage(adc_system,
                         channel);

    if (voltaje >= 3.29f)
    {
        voltaje = 3.29f;
    }

    if (voltaje <= 0.01f)
    {
        voltaje = 0.01f;
    }

    float r_ntc =
        R_FIXED * (voltaje / (3.3 - voltaje));

    float tempK =
        1.0 / ((1.0 / T0) +
        (1.0 / BETA) * log(r_ntc / R0));

    return tempK - 273.15;
}