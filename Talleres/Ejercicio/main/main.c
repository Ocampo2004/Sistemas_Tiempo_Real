#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>

// Librerías de FreeRTOS
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

// Librería de GPIO del ESP32
#include "driver/gpio.h"

// Cola para comunicar ISR -> tarea
static QueueHandle_t led_queue = NULL;

// Definición de pines
#define LED_GPIO GPIO_NUM_2
#define BUTTON_GPIO GPIO_NUM_9

// Enumeración de estados del LED (máquina de estados)
typedef enum{
    LED_2_2,     // 2s ON - 2s OFF
    LED_2_1,     // 2s ON - 1s OFF
    LED_1_1,     // 1s ON - 1s OFF
    LED_05_05,   // 0.5s ON - 0.5s OFF
    LED_OFF,     // Apagado
}led_enum_state;

// Variable global compartida con la ISR
volatile led_enum_state led_state = LED_2_2;

// Función para imprimir el estado como texto
const char *state_to_string(led_enum_state state){
    switch(state){
        case LED_2_2: return "LED_2_2";
        case LED_2_1: return "LED_2_1";
        case LED_1_1: return "LED_1_1";
        case LED_05_05: return "LED_05_05";
        case LED_OFF: return "LED_OFF";
        default: return "UNKNOWN";
    }
}

// Configuración de GPIO (LED salida + botón con interrupción)
void config_LED_and_Button(void){
    gpio_config_t io_conf = {};

    // ---------------- LED ----------------
    io_conf.intr_type = GPIO_INTR_DISABLE;        // LED no necesita interrupción
    io_conf.mode = GPIO_MODE_OUTPUT;              // Configurado como salida
    io_conf.pin_bit_mask = (1ULL<<LED_GPIO);      // Selecciona el pin
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE; // Sin pull-down
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;     // Sin pull-up
    gpio_config(&io_conf);                        // Aplica configuración

    // ---------------- BOTÓN ----------------
    io_conf.intr_type = GPIO_INTR_NEGEDGE;        // Interrupción en flanco de bajada (cuando presionas)
    io_conf.mode = GPIO_MODE_INPUT;               // Configurado como entrada
    io_conf.pin_bit_mask = (1ULL<<BUTTON_GPIO);   // Selecciona el pin
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;      // Activa pull-up interno
    gpio_config(&io_conf);                        // Aplica configuración
}

// 🚨 Rutina de interrupción (ISR)
// Se ejecuta automáticamente cuando presionas el botón
void IRAM_ATTR button_isr_handler(void* arg){
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    // Máquina de estados: cambia al siguiente estado
    switch (led_state){
        case LED_2_2: led_state = LED_2_1; break;
        case LED_2_1: led_state = LED_1_1; break;
        case LED_1_1: led_state = LED_05_05; break;
        case LED_05_05: led_state = LED_OFF; break;
        case LED_OFF: led_state = LED_2_2; break;
    }

    // Enviar nuevo estado a la cola (desde ISR)
    xQueueSendFromISR(led_queue, &led_state, &xHigherPriorityTaskWoken);

    // Si hay cambio de contexto necesario, se fuerza aquí
    if(xHigherPriorityTaskWoken){
        portYIELD_FROM_ISR();
    }
}

// Tarea encargada de controlar el LED
void led_task(void *pvParameter){
    led_enum_state current_state = LED_2_2;

    printf("Estado inicial: %s\n", state_to_string(current_state));

    while(1){
        // Espera un nuevo estado desde la cola (bloqueante)
        if(xQueueReceive(led_queue, &current_state, portMAX_DELAY)){
            printf("Nuevo estado: %s\n", state_to_string(current_state));
        }

        // Ejecuta el comportamiento según el estado
        if(current_state == LED_2_2){
            gpio_set_level(LED_GPIO, 1);                  // LED ON
            vTaskDelay(2000 / portTICK_PERIOD_MS);
            gpio_set_level(LED_GPIO, 0);                  // LED OFF
            vTaskDelay(2000 / portTICK_PERIOD_MS);
        }
        else if (current_state == LED_2_1){
            gpio_set_level(LED_GPIO, 1);
            vTaskDelay(2000 / portTICK_PERIOD_MS);
            gpio_set_level(LED_GPIO, 0);
            vTaskDelay(1000 / portTICK_PERIOD_MS);
        }
        else if (current_state == LED_1_1){
            gpio_set_level(LED_GPIO, 1);
            vTaskDelay(1000 / portTICK_PERIOD_MS);
            gpio_set_level(LED_GPIO, 0);
            vTaskDelay(1000 / portTICK_PERIOD_MS);
        }
        else if (current_state == LED_05_05){
            gpio_set_level(LED_GPIO, 1);
            vTaskDelay(500 / portTICK_PERIOD_MS);
            gpio_set_level(LED_GPIO, 0);
            vTaskDelay(500 / portTICK_PERIOD_MS);
        }
        else if (current_state == LED_OFF){
            gpio_set_level(LED_GPIO, 0);                  // LED apagado
            vTaskDelay(100 / portTICK_PERIOD_MS);
        }
    }
}

// Función principal (entry point)
void app_main(void){
    // Configura pines
    config_LED_and_Button();

    // Crear cola (puede almacenar hasta 10 estados)
    led_queue = xQueueCreate(10, sizeof(led_enum_state));

    // Instala el servicio global de interrupciones GPIO
    gpio_install_isr_service(0);

    // Asocia el botón con su ISR
    gpio_isr_handler_add(BUTTON_GPIO, button_isr_handler, NULL);

    // Crear tarea del LED
    xTaskCreate(&led_task, "led_task", 2048, NULL, 5, NULL);
}