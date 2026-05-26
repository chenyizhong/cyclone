/*
 * SPDX-FileCopyrightText: 2023-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>
#include "soc/soc_caps.h"

#if SOC_MIPI_DSI_SUPPORTED
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_idf_version.h"

#ifndef ESP_LCD_HX8399_VER_MAJOR
#define ESP_LCD_HX8399_VER_MAJOR 0
#endif
#ifndef ESP_LCD_HX8399_VER_MINOR
#define ESP_LCD_HX8399_VER_MINOR 0
#endif
#ifndef ESP_LCD_HX8399_VER_PATCH
#define ESP_LCD_HX8399_VER_PATCH 0
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int cmd;
    const void *data;
    size_t data_bytes;
    unsigned int delay_ms;
} hx8399_lcd_init_cmd_t;

typedef struct {
    const hx8399_lcd_init_cmd_t *init_cmds;
    uint16_t init_cmds_size;
    struct {
        esp_lcd_dsi_bus_handle_t dsi_bus;
        const esp_lcd_dpi_panel_config_t *dpi_config;
        uint8_t lane_num;
    } mipi_config;
} hx8399_vendor_config_t;

esp_err_t esp_lcd_new_panel_hx8399(const esp_lcd_panel_io_handle_t io,
                                   const esp_lcd_panel_dev_config_t *panel_dev_config,
                                   esp_lcd_panel_handle_t *ret_panel);

#define HX8399_PANEL_BUS_DSI_2CH_CONFIG()                 \
    {                                                     \
        .bus_id = 0,                                      \
        .num_data_lanes = 2,                              \
        .phy_clk_src = 0,                                 \
        .lane_bit_rate_mbps = 950,                        \
    }

#define HX8399_PANEL_IO_DBI_CONFIG() \
    {                                 \
        .virtual_channel = 0,         \
        .lcd_cmd_bits = 8,            \
        .lcd_param_bits = 8,          \
    }

#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(6, 0, 0)
#define HX8399_1080_1920_PANEL_30HZ_DPI_CONFIG(px_format)        \
    {                                                            \
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,             \
        .dpi_clock_freq_mhz = 75,                                \
        .virtual_channel = 0,                                    \
        .pixel_format = px_format,                               \
        .num_fbs = 1,                                            \
        .video_timing = {                                        \
            .h_size = 1080,                                      \
            .v_size = 1920,                                      \
            .hsync_back_porch = 20,                              \
            .hsync_pulse_width = 22,                             \
            .hsync_front_porch = 22,                             \
            .vsync_back_porch = 7,                               \
            .vsync_pulse_width = 7,                              \
            .vsync_front_porch = 9,                              \
        },                                                       \
        .flags.use_dma2d = true,                                 \
    }
#endif

#define HX8399_1080_1920_PANEL_30HZ_DPI_CONFIG_CF(color_format)  \
    {                                                            \
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,             \
        .dpi_clock_freq_mhz = 75,                                \
        .virtual_channel = 0,                                    \
        .in_color_format = color_format,                         \
        .num_fbs = 1,                                            \
        .video_timing = {                                        \
            .h_size = 1080,                                      \
            .v_size = 1920,                                      \
            .hsync_back_porch = 20,                              \
            .hsync_pulse_width = 22,                             \
            .hsync_front_porch = 22,                             \
            .vsync_back_porch = 7,                               \
            .vsync_pulse_width = 7,                              \
            .vsync_front_porch = 9,                              \
        },                                                       \
    }

#ifdef __cplusplus
}
#endif

#endif
