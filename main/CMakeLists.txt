idf_component_register(
    SRCS
        "main.c"
        "dht22.c"
        # For gateway firmware swap main.c ↔ gateway_main.c
    INCLUDE_DIRS "."
    REQUIRES
        esp_wifi
        esp_now
        esp_event
        nvs_flash
        driver
        esp_timer
)
