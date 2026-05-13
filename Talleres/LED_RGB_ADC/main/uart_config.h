#ifndef UART_CONFIG_H
#define UART_CONFIG_H

#include "driver/uart.h"

#define UART_PORT      UART_NUM_0
#define UART_BAUD_RATE 115200

void uart_init(void);

#endif