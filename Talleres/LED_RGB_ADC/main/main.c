#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/uart.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"

#include "library_led_c.h"
#include "uart_config.h"

// ===== BOTÓN =====
#define BTN_GPIO GPIO_NUM_4

// ===== LED RGB 1 (CONTROL POR POT) =====
#define RED_GPIO    7
#define GREEN_GPIO  18
#define BLUE_GPIO   19

// ===== LED RGB 2 (TEMPERATURA) =====
#define RED2_GPIO    8
#define GREEN2_GPIO  9
#define BLUE2_GPIO   10

// ===== ADC =====
#define ADC_CHANNEL_POT   ADC_CHANNEL_2
#define ADC_CHANNEL_TEMP  ADC_CHANNEL_3

// ===== TERMISTOR =====
#define R_FIXED 10000.0
#define BETA    3950.0
#define T0      298.15
#define R0      10000.0

// ===== UART =====
#define RX_BUF_SIZE 128

// ===== ESTADOS =====
typedef enum {
    CONFIG_RED = 0,
    CONFIG_BLUE,
    CONFIG_GREEN,
    SHOW_COLOR
} state_t;

static state_t state = CONFIG_RED;

// ===== VARIABLES RGB =====
static uint8_t red = 0;
static uint8_t green = 0;
static uint8_t blue = 0;

// ===== ACTIVAR CONTROL RGB =====
static bool pot_enabled = false;

// ===== TEMPERATURA GLOBAL =====
static float temperatura_global = 0.0;

// ===== VARIABLES INTENSIDAD LED TEMP =====
static uint8_t temp_red_intensity = 100;
static uint8_t temp_green_intensity = 100;
static uint8_t temp_blue_intensity = 100;

// ===== RANGOS POR DEFECTO =====
static float red_min = 35.0;
static float red_max = 80.0;

static float green_min = 25.0;
static float green_max = 35.0;

static float blue_min = 0.0;
static float blue_max = 25.0;

// ===== FUNCIÓN PARA NOMBRE DEL ESTADO =====
static const char* state_to_string(state_t s)
{
    switch (s) {

        case CONFIG_RED:
            return "CONFIG_RED";

        case CONFIG_BLUE:
            return "CONFIG_BLUE";

        case CONFIG_GREEN:
            return "CONFIG_GREEN";

        case SHOW_COLOR:
            return "SHOW_COLOR";

        default:
            return "UNKNOWN";
    }
}

// ===== CONFIG BOTÓN =====
static void config_button(void)
{
    gpio_config_t io_conf = {
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << BTN_GPIO),
        .pull_up_en = GPIO_PULLUP_ENABLE
    };

    gpio_config(&io_conf);
}

// ===== DETECCIÓN DE FLANCO =====
static bool button_pressed(void)
{
    if (gpio_get_level(BTN_GPIO) == 0) {

        while (gpio_get_level(BTN_GPIO) == 0) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        vTaskDelay(pdMS_TO_TICKS(50));

        return true;
    }

    return false;
}

// ===== CONVERSIÓN TEMPERATURA =====
static float calcular_temperatura(int adc_raw)
{
    float v = (float)adc_raw / 4095.0;

    if (v >= 0.999f) {
        v = 0.999f;
    }

    float r_ntc = R_FIXED * (v / (1.0 - v));

    float tempK =
        1.0 / ((1.0 / T0) + (1.0 / BETA) * log(r_ntc / R0));

    return tempK - 273.15;
}

// ===== VALIDACIÓN DE RANGOS =====
static bool ranges_overlap(float min1,
                           float max1,
                           float min2,
                           float max2)
{
    return (min1 <= max2) && (max1 >= min2);
}

// ===== MOSTRAR CONFIG =// ===== MOSTRAR CONFIGURACIÓN =====
// ===== MOSTRAR CONFIGURACIÓN =====
static void print_configuration(float temperatura_actual)
{
    printf("\n================ CONFIGURACION ================\n");

    // ===== RANGOS =====
    printf("RANGOS DE TEMPERATURA\n");

    printf("RED   -> %.1f C a %.1f C | Intensidad: %u%%\n",
           red_min,
           red_max,
           temp_red_intensity);

    printf("GREEN -> %.1f C a %.1f C | Intensidad: %u%%\n",
           green_min,
           green_max,
           temp_green_intensity);

    printf("BLUE  -> %.1f C a %.1f C | Intensidad: %u%%\n",
           blue_min,
           blue_max,
           temp_blue_intensity);

    // ===== VALORES DEL POT =====
    printf("\nVALORES CONFIGURADOS POR POTENCIOMETRO\n");

    printf("RED   = %u%%\n", red);
    printf("GREEN = %u%%\n", green);
    printf("BLUE  = %u%%\n", blue);

    // ===== TEMPERATURA =====
    printf("\nTEMPERATURA ACTUAL\n");
    printf("TEMP = %.2f C\n", temperatura_actual);

    printf("================================================\n\n");
}
// ===== PROCESAR UART =====
static void process_uart_command(char *cmd)
{
    char color;
    float min_temp;
    float max_temp;
    int intensity;

    // ===== HELP =====
    if (strncmp(cmd, "HELP", 4) == 0) {

        printf("\n============= COMANDOS UART =============\n");

        printf("RANGO R 5 20\n");
        printf("RANGO G 10 30\n");
        printf("RANGO B 15 40\n");

        printf("INTENSIDAD R 80\n");
        printf("INTENSIDAD G 50\n");
        printf("INTENSIDAD B 20\n");

        printf("SHOW\n");

        printf("=========================================\n\n");

        return;
    }

    // ===== SHOW =====
    if (strncmp(cmd, "SHOW", 4) == 0) {

        print_configuration(temperatura_global);

        return;
    }

    // ===== CONFIG RANGOS =====
    if (sscanf(cmd,
               "RANGO %c %f %f",
               &color,
               &min_temp,
               &max_temp) == 3)
    {
        if (min_temp >= max_temp) {

            printf("ERROR: Min debe ser menor que Max\n");

            return;
        }

        switch (color)
        {
            case 'R':
            case 'r':

                if (ranges_overlap(min_temp,
                                   max_temp,
                                   green_min,
                                   green_max))
                {
                    printf("ADVERTENCIA: Cruce con GREEN\n");
                }

                if (ranges_overlap(min_temp,
                                   max_temp,
                                   blue_min,
                                   blue_max))
                {
                    printf("ADVERTENCIA: Cruce con BLUE\n");
                }

                red_min = min_temp;
                red_max = max_temp;

                printf("Nuevo rango RED configurado\n");

                break;

            case 'G':
            case 'g':

                if (ranges_overlap(min_temp,
                                   max_temp,
                                   red_min,
                                   red_max))
                {
                    printf("ADVERTENCIA: Cruce con RED\n");
                }

                if (ranges_overlap(min_temp,
                                   max_temp,
                                   blue_min,
                                   blue_max))
                {
                    printf("ADVERTENCIA: Cruce con BLUE\n");
                }

                green_min = min_temp;
                green_max = max_temp;

                printf("Nuevo rango GREEN configurado\n");

                break;

            case 'B':
            case 'b':

                if (ranges_overlap(min_temp,
                                   max_temp,
                                   red_min,
                                   red_max))
                {
                    printf("ADVERTENCIA: Cruce con RED\n");
                }

                if (ranges_overlap(min_temp,
                                   max_temp,
                                   green_min,
                                   green_max))
                {
                    printf("ADVERTENCIA: Cruce con GREEN\n");
                }

                blue_min = min_temp;
                blue_max = max_temp;

                printf("Nuevo rango BLUE configurado\n");

                break;

            default:
                printf("Color invalido\n");
                break;
        }

        return;
    }

    // ===== CONFIG INTENSIDAD =====
    if (sscanf(cmd,
               "INTENSIDAD %c %d",
               &color,
               &intensity) == 2)
    {
        if (intensity < 0 || intensity > 100) {

            printf("ERROR: Intensidad 0-100\n");

            return;
        }

        switch (color)
        {
            case 'R':
            case 'r':

                temp_red_intensity = intensity;

                printf("Nueva intensidad RED\n");

                break;

            case 'G':
            case 'g':

                temp_green_intensity = intensity;

                printf("Nueva intensidad GREEN\n");

                break;

            case 'B':
            case 'b':

                temp_blue_intensity = intensity;

                printf("Nueva intensidad BLUE\n");

                break;

            default:
                printf("Color invalido\n");
                break;
        }

        return;
    }

    printf("Comando invalido\n");
}

void app_main(void)
{
    // ===== LED RGB POT =====
    led_rgb_t led = {

        .led_red = {
            .gpio_num = RED_GPIO,
            .channel = LEDC_CHANNEL_0
        },

        .led_green = {
            .gpio_num = GREEN_GPIO,
            .channel = LEDC_CHANNEL_1
        },

        .led_blue = {
            .gpio_num = BLUE_GPIO,
            .channel = LEDC_CHANNEL_2
        },

        .timer = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_13_BIT,
        .frequency = 4000,
        .speed_mode = LEDC_LOW_SPEED_MODE
    };

    // ===== LED RGB TEMP =====
    led_rgb_t led_temp = {

        .led_red = {
            .gpio_num = RED2_GPIO,
            .channel = LEDC_CHANNEL_3
        },

        .led_green = {
            .gpio_num = GREEN2_GPIO,
            .channel = LEDC_CHANNEL_4
        },

        .led_blue = {
            .gpio_num = BLUE2_GPIO,
            .channel = LEDC_CHANNEL_5
        },

        .timer = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_13_BIT,
        .frequency = 4000,
        .speed_mode = LEDC_LOW_SPEED_MODE
    };

    config_led_rgb(&led);
    config_led_rgb(&led_temp);

    config_button();

    uart_init();

    // ===== ADC =====
    adc_oneshot_unit_handle_t adc1_handle;

    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = ADC_UNIT_1,
    };

    ESP_ERROR_CHECK(
        adc_oneshot_new_unit(&init_config,
                             &adc1_handle));

    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    ESP_ERROR_CHECK(
        adc_oneshot_config_channel(adc1_handle,
                                   ADC_CHANNEL_POT,
                                   &config));

    ESP_ERROR_CHECK(
        adc_oneshot_config_channel(adc1_handle,
                                   ADC_CHANNEL_TEMP,
                                   &config));

    printf("\n===== SISTEMA INICIADO =====\n");
    printf("Escriba HELP para ver comandos\n\n");

    uint8_t data[RX_BUF_SIZE];

    while (1)
    {
        // ===== UART RX CARACTER POR CARACTER =====
static char cmd_buffer[RX_BUF_SIZE];
static uint8_t idx = 0;

uint8_t ch;

int len = uart_read_bytes(UART_PORT,
                          &ch,
                          1,
                          pdMS_TO_TICKS(10));

if (len > 0)
{
    // ECO EN TERMINAL
    uart_write_bytes(UART_PORT, (const char *)&ch, 1);

    // ENTER
    if ((ch == '\n') || (ch == '\r'))
    {
        cmd_buffer[idx] = '\0';

        if (idx > 0)
        {
            printf("\n");
            process_uart_command(cmd_buffer);
            idx = 0;
        }
    }

    // BACKSPACE
    else if ((ch == 0x08) || (ch == 0x7F))
    {
        if (idx > 0)
        {
            idx--;
        }
    }

    // CARACTER NORMAL
    else
    {
        if (idx < (RX_BUF_SIZE - 1))
        {
            cmd_buffer[idx++] = ch;
        }
    }
}

        // ===== ADC POT =====
        int adc_raw = 0;

        ESP_ERROR_CHECK(
            adc_oneshot_read(adc1_handle,
                             ADC_CHANNEL_POT,
                             &adc_raw));

        uint8_t percent = (adc_raw * 100) / 4095;

        // ===== ADC TEMP =====
        int adc_temp = 0;

        ESP_ERROR_CHECK(
            adc_oneshot_read(adc1_handle,
                             ADC_CHANNEL_TEMP,
                             &adc_temp));

        float temperatura =
            calcular_temperatura(adc_temp);

        temperatura_global = temperatura;

        // ===== BOTÓN =====
        if (button_pressed())
        {
            if (!pot_enabled) {

                pot_enabled = true;

                printf("\nCONTROL RGB ACTIVADO\n");
            }

            state++;

            if (state > SHOW_COLOR) {
                state = CONFIG_RED;
            }

            printf("Nuevo estado: %s\n",
                   state_to_string(state));
        }

        // ===== MAQUINA ESTADOS =====
        if (pot_enabled)
        {
            switch (state)
            {
                case CONFIG_RED:

                    red = percent;

                    set_led_rgb_percentage_given_values(
                        &led,
                        red,
                        0,
                        0);

                    break;

                case CONFIG_BLUE:

                    blue = percent;

                    set_led_rgb_percentage_given_values(
                        &led,
                        0,
                        0,
                        blue);

                    break;

                case CONFIG_GREEN:

                    green = percent;

                    set_led_rgb_percentage_given_values(
                        &led,
                        0,
                        green,
                        0);

                    break;

                case SHOW_COLOR:

                    set_led_rgb_percentage_given_values(
                        &led,
                        red,
                        green,
                        blue);

                    break;
            }
        }

        // ===== CONTROL TEMP =====
        if ((temperatura >= blue_min) &&
            (temperatura <= blue_max))
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                0,
                0,
                temp_blue_intensity);
        }

        else if ((temperatura >= green_min) &&
                 (temperatura <= green_max))
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                0,
                temp_green_intensity,
                0);
        }

        else if ((temperatura >= red_min) &&
                 (temperatura <= red_max))
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                temp_red_intensity,
                0,
                0);
        }

        else
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                0,
                0,
                0);
        }

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}