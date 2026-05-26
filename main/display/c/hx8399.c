#include "HX8399.h"
#include "esp_check.h"
#include "esp_lv_adapter_display.h"

static const char *TAG_LCD = "HX8399";
extern const int k_lcd_h_res;
extern const int k_lcd_v_res;
extern const gpio_num_t k_mipi_rst_io;
// 创建并初始化 HX8399 的 MIPI-DPI 面板。
esp_lcd_panel_handle_t HX8399_Init(esp_lcd_panel_io_handle_t io_handle,
                                   esp_lcd_dsi_bus_handle_t dsi_bus)
{
    // 根据撕裂规避模式计算所需的帧缓冲数量。
    uint8_t num_fbs = esp_lv_adapter_get_required_frame_buffer_count(
        ESP_LV_ADAPTER_TEAR_AVOID_MODE_DOUBLE_FULL,
        ESP_LV_ADAPTER_ROTATE_0
    );
    esp_err_t ret = ESP_OK;
    esp_lcd_panel_handle_t ret_handle = NULL;
    ESP_LOGI(TAG_LCD, "Install LCD driver of HX8399");
    // DPI 时序与输出参数配置。
    esp_lcd_dpi_panel_config_t dpi_config = {
        .virtual_channel = 0,
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = 75,
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .out_color_format = LCD_COLOR_FMT_RGB565,
        .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565, // <--- 必须显式指定！
        .num_fbs = num_fbs,
        .video_timing = {
            .h_size = k_lcd_h_res,
            .v_size = k_lcd_v_res,
            .hsync_back_porch = 20,
            .hsync_pulse_width = 22,
            .hsync_front_porch = 22,
            .vsync_back_porch = 7,
            .vsync_pulse_width = 7,
            .vsync_front_porch = 9,
        },
        // 【注意】如果是 IDF v6.0，请删除下面这行 use_dma2d
        // .flags.use_dma2d = 1,
        // .flags.disable_lp = 1,
    };

    // HX8399 面板私有配置。
    hx8399_vendor_config_t vendor_config = {
        .mipi_config = {
            .dsi_bus = dsi_bus,
            .dpi_config = &dpi_config,
            .lane_num = 2,
        },
    };
    
    // 面板公共配置参数。
    esp_lcd_panel_dev_config_t panel_config = {
        .bits_per_pixel = 16,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .reset_gpio_num = k_mipi_rst_io,
        .vendor_config = &vendor_config,
    };

    ret = esp_lcd_new_panel_hx8399(io_handle, &panel_config, &ret_handle);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_new_panel_hx8399 error");

    ret = esp_lcd_panel_reset(ret_handle);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_reset error");

    ret = esp_lcd_panel_init(ret_handle);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_init error");

    // 【新增】如果是 IDF v6.0，需在此处启用 DMA2D
    // ret = esp_lcd_dpi_panel_enable_dma2d(ret_handle);
    // ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "enable dma2d error");

    ret = esp_lcd_panel_disp_on_off(ret_handle, true);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_disp_on_off error");

    return ret_handle;

err:
    ESP_LOGE(TAG_LCD, "error name: %s", esp_err_to_name(ret));
    return ret_handle;
}
