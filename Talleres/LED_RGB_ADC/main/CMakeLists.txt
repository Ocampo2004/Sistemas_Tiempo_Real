idf_component_register(
    SRCS  "main.c" "library_led_c.c" "uart_config.c" "adc_lib.c" "button.c" "uart_commands.c"
    PRIV_REQUIRES driver esp_adc freertos
    INCLUDE_DIRS "."
)