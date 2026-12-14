idf_component_register(SRCS "epd37.c" "epd37_raster.c" "epd.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_gpio esp_driver_spi esp_timer esp_psram)
