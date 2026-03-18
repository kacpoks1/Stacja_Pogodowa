idf_component_register(SRCS "mipi_dsi_lcd_example_main.c" "lvgl_demo_ui.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_lcd esp_lcd_st7701 esp_hw_support esp_driver_gpio esp_timer esp_system lvgl)