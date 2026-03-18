#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_ldo_regulator.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lvgl.h"
#include "esp_lcd_st7701.h"
#include "esp_task_wdt.h"

static const char *TAG = "guition_dsi";

// --- PARAMETRY JC4880P443 (4.3" 480x800) ---
#define EXAMPLE_MIPI_DSI_LCD_H_RES    480
#define EXAMPLE_MIPI_DSI_LCD_V_RES    800

// --- PINY GUITION P4 ---
#define PIN_NUM_BK_LIGHT       23  // Podświetlenie
#define PIN_NUM_LCD_RST        5   // Reset
#define PIN_LCD_PWR_EN         21  // Power Enable

void app_main(void) {
    // 1. CAŁKOWITE UBICIE WATCHDOGA (na czas testów)
    esp_task_wdt_delete(NULL);

    ESP_LOGW(TAG, "Step 0: Hard-on Backlight & GPIO...");
    
    // Konfiguracja GPIO w sposób pewny
    gpio_reset_pin(PIN_NUM_BK_LIGHT);
    gpio_set_direction(PIN_NUM_BK_LIGHT, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_NUM_BK_LIGHT, 1); // TERAZ POWINNO ŚWIECIĆ

    gpio_reset_pin(PIN_LCD_PWR_EN);
    gpio_set_direction(PIN_LCD_PWR_EN, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_LCD_PWR_EN, 1);

    gpio_reset_pin(PIN_NUM_LCD_RST);
    gpio_set_direction(PIN_NUM_LCD_RST, GPIO_MODE_OUTPUT);

    // 2. ZASILANIE LDO (Kluczowe dla ESP32-P4)
    ESP_LOGI(TAG, "Step 1: Enabling LDOs (1.1V for DPHY)...");
    esp_ldo_channel_handle_t ldo1_hdl = NULL;
    esp_ldo_channel_handle_t ldo3_hdl = NULL;

    // LDO1: Zazwyczaj 3.3V dla peryferiów
    esp_ldo_channel_config_t ldo1_cfg = { .chan_id = 1, .voltage_mv = 3300 };
    // LDO3: MUSI BYĆ 1.1V dla MIPI DPHY (to tu zwykle wisi kod!)
    esp_ldo_channel_config_t ldo3_cfg = { .chan_id = 3, .voltage_mv = 1100 };

    ESP_ERROR_CHECK(esp_ldo_acquire_channel(&ldo1_cfg, &ldo1_hdl));
    ESP_ERROR_CHECK(esp_ldo_acquire_channel(&ldo3_cfg, &ldo3_hdl));
    vTaskDelay(pdMS_TO_TICKS(100));

    // 3. RESET SEKWENCJA
    ESP_LOGI(TAG, "Step 2: Resetting LCD...");
    gpio_set_level(PIN_NUM_LCD_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(PIN_NUM_LCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(200));

    // 4. MIPI DSI BUS
    ESP_LOGI(TAG, "Step 3: DSI Bus Init (Czekaj...)");
    esp_lcd_dsi_bus_handle_t mipi_dsi_bus;
    esp_lcd_dsi_bus_config_t bus_config = {
        .bus_id = 0,
        .num_data_lanes = 2,
        .phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT,
        .lane_bit_rate_mbps = 480, 
    };
    // JEŚLI TU WISI: SPRAWDŹ XTAL 40MHZ W MENUCONFIG!
    ESP_ERROR_CHECK(esp_lcd_new_dsi_bus(&bus_config, &mipi_dsi_bus));
    ESP_LOGI(TAG, ">>> DSI BUS OK! <<<");

    // 5. DBI IO
    esp_lcd_panel_io_handle_t mipi_dbi_io;
    esp_lcd_dbi_io_config_t dbi_config = {
        .virtual_channel = 0,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_dbi(mipi_dsi_bus, &dbi_config, &mipi_dbi_io));

    // 6. PANEL ST7701
    ESP_LOGI(TAG, "Step 4: ST7701 Init...");
    st7701_vendor_config_t vendor_config = {
        .mipi_config = {
            .dsi_bus = mipi_dsi_bus,
            .dpi_config = &(esp_lcd_dpi_panel_config_t){
                .virtual_channel = 0,
                .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
                .dpi_clock_freq_mhz = 24,
                .in_color_format = LCD_COLOR_FMT_RGB888,
                .video_timing = {
                    .h_size = 480, .v_size = 800,
                    .hsync_back_porch = 40, .hsync_pulse_width = 10, .hsync_front_porch = 40,
                    .vsync_back_porch = 16, .vsync_pulse_width = 2, .vsync_front_porch = 16,
                },
            },
        },
        .flags.use_mipi_interface = 1,
    };

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = -1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 24,
        .vendor_config = &vendor_config,
    };

    esp_lcd_panel_handle_t panel_hdl = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7701(mipi_dbi_io, &panel_config, &panel_hdl));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_hdl));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_hdl, true));

    ESP_LOGW(TAG, ">>> WSZYSTKO GOTOWE, POWINNO DZIAŁAĆ! <<<");

    while(1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        ESP_LOGI(TAG, "Działa...");
    }
}