#ifndef HX8399_H
#define HX8399_H

#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "driver/ledc.h"
#include "esp_lcd_hx8399.h"

esp_lcd_panel_handle_t HX8399_Init(esp_lcd_panel_io_handle_t io_handle,
                                   esp_lcd_dsi_bus_handle_t dsi_bus);

#endif
