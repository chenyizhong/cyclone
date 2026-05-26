#include "JD9365.h"
#include "esp_check.h"
#include "esp_lv_adapter_display.h"
static const char *TAG_LCD = "JD9365";
extern const int k_lcd_h_res;
extern const int k_lcd_v_res;
extern const gpio_num_t k_mipi_rst_io;

// 必须与 LVGL 初始化时使用的模式保持一致

// 获取该模式需要的 Buffer 数量 (TRIPLE_FULL 通常需要 3 个)


esp_lcd_panel_handle_t JD9365_Init(esp_lcd_panel_io_handle_t io_handle, esp_lcd_dsi_bus_handle_t dsi_bus) 
{
    esp_err_t ret = ESP_OK;
    esp_lcd_panel_handle_t ret_handle = NULL;

    esp_lv_adapter_tear_avoid_mode_t tear_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DOUBLE_FULL;
    // 根据撕裂规避模式计算所需的帧缓冲数量。
    uint8_t num_fbs = esp_lv_adapter_get_required_frame_buffer_count(tear_mode, ESP_LV_ADAPTER_ROTATE_90);

    esp_lcd_dpi_panel_config_t dpi_config = {
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,     
        .dpi_clock_freq_mhz = 69.9072,  // 60hz  这个值可以自己算的 (800+20+20+40)*(1280+10+4+30)* 刷新频率 = dpi_clock_freq_mhz                 
        .virtual_channel = 0,                            
        .in_color_format = LCD_COLOR_FMT_RGB565,   
        .out_color_format = LCD_COLOR_FMT_RGB565,
        .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565, // <--- 必须显式指定！                  
        .num_fbs = num_fbs,                                    
        .video_timing = {                                
            .h_size = 800,                               
            .v_size = 1280,                              
            .hsync_back_porch = 20,                      
            .hsync_pulse_width = 20,                     
            .hsync_front_porch = 40,                     
            .vsync_back_porch = 10,                      
            .vsync_pulse_width = 4,                      
            .vsync_front_porch = 30,                     
        },                                               
    };
    esp_lcd_jd9365_vendor_config_t vendor_config = {
        .flags = {
            .use_mipi_interface = 1,
        },
        .mipi_config = {
            .dsi_bus = dsi_bus,
            .dpi_config = &dpi_config,
            .lane_num = 2,
        },
    };
    esp_lcd_panel_dev_config_t panel_config = {
        .bits_per_pixel = 16,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .reset_gpio_num = GPIO_NUM_29,// cyclone p4+c5 底板
        .vendor_config = &vendor_config,
    };

    ret = esp_lcd_new_panel_jd9365(io_handle, &panel_config, &ret_handle); 
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_new_panel_jd9365 error");

    ret = esp_lcd_panel_reset(ret_handle);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_reset error");

    ret = esp_lcd_panel_init(ret_handle);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_init error");

    // ret = esp_lcd_panel_mirror(ret_handle, true, false);
    // ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_mirror error");

    ret = esp_lcd_panel_disp_on_off(ret_handle, true);
    ESP_GOTO_ON_ERROR(ret, err, TAG_LCD, "esp_lcd_panel_disp_on_off error");
    
    return ret_handle;

err:
    ESP_LOGE(TAG_LCD, "error name: %s", esp_err_to_name(ret));
    return ret_handle;
}

