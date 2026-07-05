idf_component_register(
    SRCS "ssd1306.c"
    INCLUDE_DIRS "."
    REQUIRES driver log freertos esp_driver_i2c
)