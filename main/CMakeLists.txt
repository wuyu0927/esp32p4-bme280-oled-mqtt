idf_component_register(
    SRCS "hello_world_main.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_i2c bme280
    REQUIRES ssd1306
     PRIV_REQUIRES esp_wifi esp_event esp_netif esp_http_client nvs_flash
)