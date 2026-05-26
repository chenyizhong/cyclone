#pragma once
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "driver/ledc.h"
#include "esp_lcd_jd9365.h"
#include "esp_lv_adapter_display.h"
                // Call this function to adjust the brightness of the backlight. The value of the parameter Light ranges from 0 to 100

esp_lcd_panel_handle_t JD9365_Init(esp_lcd_panel_io_handle_t io_handle, esp_lcd_dsi_bus_handle_t dsi_bus);