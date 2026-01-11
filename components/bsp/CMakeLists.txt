idf_component_register(
    SRCS "st7789_driver.c" 
    INCLUDE_DIRS "."
    REQUIRES esp_lcd esp_timer driver
)
