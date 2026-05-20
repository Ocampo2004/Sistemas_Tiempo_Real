#include "button.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ===== CONFIG BUTTON =====
void button_init(gpio_num_t button_gpio)
{
    gpio_config_t io_conf = {
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << button_gpio),
        .pull_up_en = GPIO_PULLUP_ENABLE
    };

    gpio_config(&io_conf);
}

// ===== DETECCIÓN FLANCO =====
bool button_pressed(gpio_num_t button_gpio)
{
    if (gpio_get_level(button_gpio) == 0)
    {
        while (gpio_get_level(button_gpio) == 0)
        {
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        vTaskDelay(pdMS_TO_TICKS(50));

        return true;
    }

    return false;
}