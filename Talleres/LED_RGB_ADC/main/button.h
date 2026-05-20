#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>
#include "driver/gpio.h"

void button_init(gpio_num_t button_gpio);

bool button_pressed(gpio_num_t button_gpio);

#endif