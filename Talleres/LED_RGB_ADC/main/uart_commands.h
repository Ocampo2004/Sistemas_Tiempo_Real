#ifndef UART_COMMANDS_H
#define UART_COMMANDS_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    CONFIG_RED = 0,
    CONFIG_BLUE,
    CONFIG_GREEN,
    SHOW_COLOR
} state_t;

typedef struct
{
    uint8_t red;
    uint8_t green;
    uint8_t blue;

    float temperatura;
    float voltaje;

    bool pot_enabled;

    state_t state;

    uint8_t temp_red_intensity;
    uint8_t temp_green_intensity;
    uint8_t temp_blue_intensity;

    float red_min;
    float red_max;

    float green_min;
    float green_max;

    float blue_min;
    float blue_max;

} system_data_t;

// ===== PRINT =====
void print_configuration(system_data_t *sys);

// ===== UART COMMANDS =====
void process_uart_command(char *cmd,
                          system_data_t *sys);

// ===== STATE STRING =====
const char* state_to_string(state_t s);

#endif