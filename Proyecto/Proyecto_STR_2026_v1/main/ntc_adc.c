#include "ntc_adc.h"
#include "app_config.h"

#include <math.h>
#include <string.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_check.h"
#include "esp_adc/adc_cali_scheme.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ntc_adc";

static float clamp_float(float value, float min_value, float max_value)
{
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static esp_err_t ntc_adc_raw_to_voltage(ntc_adc_t *ntc, int adc_raw, float *voltage_v)
{
    if (!ntc || !voltage_v) return ESP_ERR_INVALID_ARG;

    if (ntc->calibration_enabled) {
        int voltage_mv = 0;

        ESP_RETURN_ON_ERROR(
            adc_cali_raw_to_voltage(ntc->cali_handle, adc_raw, &voltage_mv),
            TAG,
            "adc_cali_raw_to_voltage failed"
        );

        *voltage_v = voltage_mv / 1000.0f;
    } else {
        *voltage_v = ((float)adc_raw / 4095.0f) * APP_NTC_VCC;
    }

    return ESP_OK;
}

static esp_err_t ntc_adc_read_filtered_raw(ntc_adc_t *ntc, int *raw_average)
{
    if (!ntc || !raw_average) return ESP_ERR_INVALID_ARG;

    int raw = 0;
    int raw_min = 4095;
    int raw_max = 0;
    int64_t raw_sum = 0;

    const int sample_count = APP_NTC_SAMPLE_COUNT;

    for (int i = 0; i < sample_count; i++) {
        ESP_RETURN_ON_ERROR(
            adc_oneshot_read(ntc->adc_handle, APP_NTC_ADC_CHANNEL, &raw),
            TAG,
            "adc_oneshot_read failed"
        );

        raw_sum += raw;

        if (raw < raw_min) raw_min = raw;
        if (raw > raw_max) raw_max = raw;

        if (APP_NTC_SAMPLE_DELAY_MS > 0) {
            vTaskDelay(pdMS_TO_TICKS(APP_NTC_SAMPLE_DELAY_MS));
        }
    }

    if (sample_count >= 5) {
        // Descartamos el valor más alto y el más bajo para reducir picos de ruido.
        raw_sum -= raw_min;
        raw_sum -= raw_max;
        *raw_average = (int)(raw_sum / (sample_count - 2));
    } else {
        *raw_average = (int)(raw_sum / sample_count);
    }

    return ESP_OK;
}

static float ntc_adc_voltage_to_temperature(float voltage)
{
    // Evita divisiones por cero o valores imposibles.
    if (voltage >= (APP_NTC_VCC - 0.01f)) {
        voltage = APP_NTC_VCC - 0.01f;
    }

    if (voltage <= 0.01f) {
        voltage = 0.01f;
    }

    float r_ntc = 0.0f;

#if APP_NTC_TO_GND
    // Conexión:
    // VCC -> Resistencia fija -> ADC -> NTC -> GND
    r_ntc = APP_NTC_FIXED_RESISTOR_OHM * (voltage / (APP_NTC_VCC - voltage));
#else
    // Conexión:
    // VCC -> NTC -> ADC -> Resistencia fija -> GND
    r_ntc = APP_NTC_FIXED_RESISTOR_OHM * ((APP_NTC_VCC - voltage) / voltage);
#endif

    if (r_ntc < 1.0f) {
        r_ntc = 1.0f;
    }

    float temp_k = 1.0f /
                   ((1.0f / APP_NTC_T0_K) +
                   (1.0f / APP_NTC_BETA) *
                   logf(r_ntc / APP_NTC_R0_OHM));

    return temp_k - 273.15f;
}

static float ntc_adc_apply_temperature_filter(ntc_adc_t *ntc, float new_temperature_c)
{
    if (!ntc) return new_temperature_c;

    // Si la lectura se sale de un rango razonable, la limitamos.
    new_temperature_c = clamp_float(new_temperature_c,
                                    APP_NTC_MIN_VALID_C,
                                    APP_NTC_MAX_VALID_C);

    if (!ntc->filter_initialized) {
        ntc->filtered_temperature_c = new_temperature_c;
        ntc->filter_initialized = true;
        return ntc->filtered_temperature_c;
    }

#if APP_NTC_USE_JUMP_FILTER
    float diff = new_temperature_c - ntc->filtered_temperature_c;

    if (fabsf(diff) > APP_NTC_MAX_JUMP_C) {
        if (diff > 0.0f) {
            new_temperature_c = ntc->filtered_temperature_c + APP_NTC_MAX_JUMP_C;
        } else {
            new_temperature_c = ntc->filtered_temperature_c - APP_NTC_MAX_JUMP_C;
        }

        ESP_LOGW(TAG,
                 "Temperature jump limited. Filtered: %.2f C, adjusted input: %.2f C",
                 ntc->filtered_temperature_c,
                 new_temperature_c);
    }
#endif

    // Filtro exponencial:
    // temp_filtrada = temp_anterior + alpha * (temp_nueva - temp_anterior)
    ntc->filtered_temperature_c =
        ntc->filtered_temperature_c +
        APP_NTC_FILTER_ALPHA *
        (new_temperature_c - ntc->filtered_temperature_c);

    return ntc->filtered_temperature_c;
}

esp_err_t ntc_adc_init(ntc_adc_t *ntc)
{
    if (!ntc) return ESP_ERR_INVALID_ARG;

    memset(ntc, 0, sizeof(ntc_adc_t));

    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = APP_NTC_ADC_UNIT,
    };

    ESP_RETURN_ON_ERROR(
        adc_oneshot_new_unit(&init_config, &ntc->adc_handle),
        TAG,
        "adc_oneshot_new_unit failed"
    );

    adc_oneshot_chan_cfg_t channel_config = {
        .atten = APP_NTC_ADC_ATTEN,
        .bitwidth = APP_NTC_ADC_BITWIDTH,
    };

    ESP_RETURN_ON_ERROR(
        adc_oneshot_config_channel(ntc->adc_handle,
                                   APP_NTC_ADC_CHANNEL,
                                   &channel_config),
        TAG,
        "adc channel config failed"
    );

    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = APP_NTC_ADC_UNIT,
        .chan = APP_NTC_ADC_CHANNEL,
        .atten = APP_NTC_ADC_ATTEN,
        .bitwidth = APP_NTC_ADC_BITWIDTH,
    };

    esp_err_t err =
        adc_cali_create_scheme_curve_fitting(&cali_config,
                                             &ntc->cali_handle);

    if (err == ESP_OK) {
        ntc->calibration_enabled = true;
        ESP_LOGI(TAG, "ADC calibration enabled using curve fitting");
    } else if (err == ESP_ERR_NOT_SUPPORTED) {
        ntc->calibration_enabled = false;
        ESP_LOGW(TAG, "ADC calibration scheme not supported, using raw estimation");
    } else {
        ntc->calibration_enabled = false;
        ESP_LOGW(TAG, "ADC calibration init failed: %s. Using raw estimation",
                 esp_err_to_name(err));
    }

    ESP_LOGI(TAG,
             "NTC config: R0=%.1f ohm, Beta=%.1f, Rfixed=%.1f ohm, samples=%d, alpha=%.2f",
             APP_NTC_R0_OHM,
             APP_NTC_BETA,
             APP_NTC_FIXED_RESISTOR_OHM,
             APP_NTC_SAMPLE_COUNT,
             APP_NTC_FILTER_ALPHA);

    return ESP_OK;
}

esp_err_t ntc_adc_read(ntc_adc_t *ntc,
                       int *raw,
                       float *voltage_v,
                       float *temperature_c)
{
    if (!ntc || !raw || !voltage_v || !temperature_c) {
        return ESP_ERR_INVALID_ARG;
    }

    int adc_raw_average = 0;
    float voltage = 0.0f;

    ESP_RETURN_ON_ERROR(
        ntc_adc_read_filtered_raw(ntc, &adc_raw_average),
        TAG,
        "filtered raw read failed"
    );

    ESP_RETURN_ON_ERROR(
        ntc_adc_raw_to_voltage(ntc, adc_raw_average, &voltage),
        TAG,
        "raw to voltage failed"
    );

    float raw_temperature_c = ntc_adc_voltage_to_temperature(voltage);

    if (!isfinite(raw_temperature_c)) {
        ESP_LOGW(TAG, "Invalid temperature calculation. Raw=%d, voltage=%.3f V",
                 adc_raw_average,
                 voltage);

        return ESP_ERR_INVALID_RESPONSE;
    }

    float filtered_temperature_c =
        ntc_adc_apply_temperature_filter(ntc, raw_temperature_c);

    *raw = adc_raw_average;
    *voltage_v = voltage;
    *temperature_c = filtered_temperature_c;

    return ESP_OK;
}

void ntc_adc_deinit(ntc_adc_t *ntc)
{
    if (!ntc) return;

    if (ntc->calibration_enabled && ntc->cali_handle) {
        adc_cali_delete_scheme_curve_fitting(ntc->cali_handle);
    }

    if (ntc->adc_handle) {
        adc_oneshot_del_unit(ntc->adc_handle);
    }

    memset(ntc, 0, sizeof(ntc_adc_t));
}