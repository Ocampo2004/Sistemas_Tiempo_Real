#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/uart.h"

#include "library_led_c.h"
#include "uart_config.h"

#include "adc_lib.h"
#include "button.h"
#include "uart_commands.h"

// ===== BOTÓN =====
#define BTN_GPIO GPIO_NUM_4

// ===== LED RGB 1 =====
#define RED_GPIO    5
#define GREEN_GPIO  18
#define BLUE_GPIO   19

// ===== LED RGB 2 =====
#define RED2_GPIO    8
#define GREEN2_GPIO  9
#define BLUE2_GPIO   10

// ===== ADC =====
#define ADC_CHANNEL_POT   ADC_CHANNEL_2
#define ADC_CHANNEL_TEMP  ADC_CHANNEL_3

// ===== UART =====
#define RX_BUF_SIZE 128

void app_main(void)
{
    // ===== ESTRUCTURA DEL SISTEMA =====
    system_data_t sys = {

        .red = 0,
        .green = 0,
        .blue = 0,

        .temperatura = 0,
        .voltaje = 0,

        .pot_enabled = false,

        .state = CONFIG_RED,

        .temp_red_intensity = 100,
        .temp_green_intensity = 100,
        .temp_blue_intensity = 100,

        .red_min = 35,
        .red_max = 80,

        .green_min = 25,
        .green_max = 35,

        .blue_min = 0,
        .blue_max = 25
    };

    // ===== ADC =====
    adc_system_t adc_system;

    adc_init(&adc_system);

    // ===== LED RGB POT =====
    led_rgb_t led = {

        .led_red = {
            .gpio_num = RED_GPIO,
            .channel = LEDC_CHANNEL_0,
            .duty = 0
        },

        .led_green = {
            .gpio_num = GREEN_GPIO,
            .channel = LEDC_CHANNEL_1,
            .duty = 0
        },

        .led_blue = {
            .gpio_num = BLUE_GPIO,
            .channel = LEDC_CHANNEL_2,
            .duty = 0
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
            .channel = LEDC_CHANNEL_3,
            .duty = 0
        },

        .led_green = {
            .gpio_num = GREEN2_GPIO,
            .channel = LEDC_CHANNEL_4,
            .duty = 0
        },

        .led_blue = {
            .gpio_num = BLUE2_GPIO,
            .channel = LEDC_CHANNEL_5,
            .duty = 0
        },

        .timer = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_13_BIT,
        .frequency = 4000,
        .speed_mode = LEDC_LOW_SPEED_MODE
    };

    // ===== CONFIGURACIONES =====
    config_led_rgb(&led);

    config_led_rgb(&led_temp);

    button_init(BTN_GPIO);

    uart_init();

    printf("\n===== SISTEMA INICIADO =====\n");
    printf("Escriba HELP para ver comandos\n\n");

    // ===== UART =====
    uint8_t ch;

    static char cmd_buffer[RX_BUF_SIZE];

    static uint8_t idx = 0;

    while (1)
    {
        // ===== UART RX =====
        int len = uart_read_bytes(UART_PORT,
                                  &ch,
                                  1,
                                  pdMS_TO_TICKS(10));

        if (len > 0)
        {
            // ===== ECO =====
            uart_write_bytes(UART_PORT,
                             (const char *)&ch,
                             1);

            // ===== ENTER =====
            if ((ch == '\n') || (ch == '\r'))
            {
                cmd_buffer[idx] = '\0';

                if (idx > 0)
                {
                    printf("\n");

                    process_uart_command(cmd_buffer,
                                         &sys);

                    idx = 0;
                }
            }

            // ===== BACKSPACE =====
            else if ((ch == 0x08) || (ch == 0x7F))
            {
                if (idx > 0)
                {
                    idx--;
                }
            }

            // ===== CARACTER NORMAL =====
            else
            {
                if (idx < (RX_BUF_SIZE - 1))
                {
                    cmd_buffer[idx++] = ch;
                }
            }
        }

        // ===== ADC POT =====
        uint8_t percent =
            adc_read_percentage(&adc_system,
                                ADC_CHANNEL_POT);

        // ===== ADC TEMP =====
        sys.voltaje =
            adc_read_voltage(&adc_system,
                             ADC_CHANNEL_TEMP);

        sys.temperatura =
            adc_read_temperature(&adc_system,
                                 ADC_CHANNEL_TEMP);

        // ===== BOTÓN =====
        if (button_pressed(BTN_GPIO))
        {
            if (!sys.pot_enabled)
            {
                sys.pot_enabled = true;

                printf("\nCONTROL RGB ACTIVADO\n");
            }

            // ===== AVANZAR ESTADO =====
            sys.state++;

            // ===== SI TERMINÓ → REINICIAR =====
            if (sys.state > SHOW_COLOR)
            {
                sys.state = CONFIG_RED;

                sys.red = 0;
                sys.green = 0;
                sys.blue = 0;

                printf("\nREINICIANDO CONFIGURACION RGB\n");
            }

            printf("Estado: %s\n",
                   state_to_string(sys.state));
        }

        // ===== RGB POT =====
        if (sys.pot_enabled)
        {
            switch (sys.state)
            {
                // ===== CONFIGURAR ROJO =====
                case CONFIG_RED:

                    sys.red = percent;

                    // SOLO ROJO
                    set_led_rgb_percentage_given_values(
                        &led,
                        sys.red,
                        0,
                        0);

                    break;

                // ===== CONFIGURAR AZUL =====
                case CONFIG_BLUE:

                    sys.blue = percent;

                    // SOLO AZUL
                    set_led_rgb_percentage_given_values(
                        &led,
                        0,
                        0,
                        sys.blue);

                    break;

                // ===== CONFIGURAR VERDE =====
                case CONFIG_GREEN:

                    sys.green = percent;

                    // SOLO VERDE
                    set_led_rgb_percentage_given_values(
                        &led,
                        0,
                        sys.green,
                        0);

                    break;

                // ===== MOSTRAR COLOR FINAL =====
                case SHOW_COLOR:

                    set_led_rgb_percentage_given_values(
                        &led,
                        sys.red,
                        sys.green,
                        sys.blue);

                    break;
            }
        }

        // ===== LED TEMPERATURA =====
        if ((sys.temperatura >= sys.blue_min) &&
            (sys.temperatura <= sys.blue_max))
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                0,
                0,
                sys.temp_blue_intensity);
        }

        else if ((sys.temperatura >= sys.green_min) &&
                 (sys.temperatura <= sys.green_max))
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                0,
                sys.temp_green_intensity,
                0);
        }

        else if ((sys.temperatura >= sys.red_min) &&
                 (sys.temperatura <= sys.red_max))
        {
            set_led_rgb_percentage_given_values(
                &led_temp,
                sys.temp_red_intensity,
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