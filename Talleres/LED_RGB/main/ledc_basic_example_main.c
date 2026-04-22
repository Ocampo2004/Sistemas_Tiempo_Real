#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#include "driver/ledc.h"
#include "esp_err.h"
#include "library_led_c.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Configuraciones LEDC
#define LEDC_TIMER              LEDC_TIMER_0
#define LEDC_MODE               LEDC_LOW_SPEED_MODE
#define LEDC_DUTY_RES           LEDC_TIMER_13_BIT
#define LEDC_FREQUENCY          (4000)

//Definicion de pines  de los LED RGB
#define LED_RGB_RED_GPIO        GPIO_NUM_7
#define LED_RGB_GREEN_GPIO      GPIO_NUM_18
#define LED_RGB_BLUE_GPIO       GPIO_NUM_19

// Definicion de pines de los botones
#define BTN_RED                 GPIO_NUM_2
#define BTN_GREEN               GPIO_NUM_3
#define BTN_BLUE                GPIO_NUM_4

// definiciones para el incremento ciclico
#define STEP_PERCENT            10U
#define MAX_PERCENT             100U

// variables globales para almacenar el porcentaje de cada color
static uint8_t red = 0U;
static uint8_t green = 0U;
static uint8_t blue = 0U;

// Configuracion de los botones
static void config_buttons(void)
{
    const gpio_config_t io_conf = {
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << BTN_RED) |
                        (1ULL << BTN_GREEN) |
                        (1ULL << BTN_BLUE),
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
}

// Incremento ciclico del porcentaje
static uint8_t step_up(uint8_t value)
{
    value += STEP_PERCENT;

    if (value > MAX_PERCENT) {
        value = 0U;
    }

    return value;
}

// Funcion para detectar pulsacion de boton 
static bool button_pressed(gpio_num_t pin)
{
    if (gpio_get_level(pin) == 0) {

        while (gpio_get_level(pin) == 0) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        vTaskDelay(pdMS_TO_TICKS(20));
        return true;
    }
    return false;
}

void app_main(void)
{
    //configuracion de la estructura para el LED RGB
    led_rgb_t led_rgb = {
        .led_red = {
            .duty = 0,
            .gpio_num = LED_RGB_RED_GPIO,
            .channel = LEDC_CHANNEL_0
        },
        .led_green = {
            .duty = 0,
            .gpio_num = LED_RGB_GREEN_GPIO,
            .channel = LEDC_CHANNEL_1
        },
        .led_blue = {
            .duty = 0,
            .gpio_num = LED_RGB_BLUE_GPIO,
            .channel = LEDC_CHANNEL_2
        },
        .timer = LEDC_TIMER,
        .duty_resolution = LEDC_DUTY_RES,
        .frequency = LEDC_FREQUENCY,
        .speed_mode = LEDC_MODE
    };

    //iniciar el programa configurando el LED RGB y los botones
    config_led_rgb(&led_rgb);
    config_buttons();

    printf("Sistema RGB iniciado\n");

    // Estado inicial
    set_led_rgb_percentage_given_values(&led_rgb, red, green, blue);
    // Bucle principal para detectar pulsaciones y actualizar el LED RGB
    while (1)
    {
        if (button_pressed(BTN_RED))
        {
            red = step_up(red);
            printf("R:%u%% G:%u%% B:%u%%\n", red, green, blue);
        }

        if (button_pressed(BTN_GREEN))
        {
            green = step_up(green);
            printf("R:%u%% G:%u%% B:%u%%\n", red, green, blue);
        }

        if (button_pressed(BTN_BLUE))
        {
            blue = step_up(blue);
            printf("R:%u%% G:%u%% B:%u%%\n", red, green, blue);
        }

        // Actualizar PWM
        set_led_rgb_percentage_given_values(&led_rgb, red, green, blue);

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}