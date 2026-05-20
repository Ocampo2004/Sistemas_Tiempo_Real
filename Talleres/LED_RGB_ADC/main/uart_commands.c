#include "uart_commands.h"

#include <stdio.h>
#include <string.h>

// ===== STATE STRING =====
const char* state_to_string(state_t s)
{
    switch (s)
    {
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

// ===== PRINT =====
void print_configuration(system_data_t *sys)
{
    printf("\n================ CONFIGURACION ================\n");

    printf("\n----- RANGOS TEMPERATURA -----\n");

    printf("RED   -> %.1f C a %.1f C | Intensidad: %u%%\n",
           sys->red_min,
           sys->red_max,
           sys->temp_red_intensity);

    printf("GREEN -> %.1f C a %.1f C | Intensidad: %u%%\n",
           sys->green_min,
           sys->green_max,
           sys->temp_green_intensity);

    printf("BLUE  -> %.1f C a %.1f C | Intensidad: %u%%\n",
           sys->blue_min,
           sys->blue_max,
           sys->temp_blue_intensity);

    printf("\n----- RGB POT -----\n");

    printf("RED   = %u%%\n", sys->red);
    printf("GREEN = %u%%\n", sys->green);
    printf("BLUE  = %u%%\n", sys->blue);

    printf("\n----- SENSOR -----\n");

    printf("Voltaje ADC = %.2f V\n", sys->voltaje);
    printf("Temperatura = %.2f C\n", sys->temperatura);

    printf("================================================\n\n");
}

// ===== UART COMMANDS =====
void process_uart_command(char *cmd,
                          system_data_t *sys)
{
    char color;
    float min_temp;
    float max_temp;
    int intensity;

    // ===== HELP =====
    if (strncmp(cmd, "HELP", 4) == 0)
    {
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
    if (strncmp(cmd, "SHOW", 4) == 0)
    {
        print_configuration(sys);
        return;
    }

    // ===== RANGO =====
    if (sscanf(cmd,
               "RANGO %c %f %f",
               &color,
               &min_temp,
               &max_temp) == 3)
    {
        switch (color)
        {
            case 'R':
            case 'r':

                sys->red_min = min_temp;
                sys->red_max = max_temp;

                printf("Nuevo rango RED\n");

                break;

            case 'G':
            case 'g':

                sys->green_min = min_temp;
                sys->green_max = max_temp;

                printf("Nuevo rango GREEN\n");

                break;

            case 'B':
            case 'b':

                sys->blue_min = min_temp;
                sys->blue_max = max_temp;

                printf("Nuevo rango BLUE\n");

                break;
        }

        return;
    }

    // ===== INTENSIDAD =====
    if (sscanf(cmd,
               "INTENSIDAD %c %d",
               &color,
               &intensity) == 2)
    {
        switch (color)
        {
            case 'R':
            case 'r':

                sys->temp_red_intensity = intensity;
                break;

            case 'G':
            case 'g':

                sys->temp_green_intensity = intensity;
                break;

            case 'B':
            case 'b':

                sys->temp_blue_intensity = intensity;
                break;
        }

        printf("Nueva intensidad configurada\n");

        return;
    }

    printf("Comando invalido\n");
}