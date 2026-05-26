#include "GUI.h"

#include "HX8399.h"
#include "esp_lcd_hx8399.h"

#include "JD9365.h"
#include "esp_lcd_Jd9365.h"
#include "TFT_LCD_HAL.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_lv_adapter.h"

static const char *TAG = "GUI";

// 面板/LVGL 句柄，全局共享给显示与 UI 模块。
esp_lcd_panel_io_handle_t g_panel_io_handle = NULL;
esp_lcd_panel_handle_t g_panel_handle = NULL;
esp_lcd_touch_handle_t g_touch_handle = NULL;
lv_display_t *g_lvgl_display = NULL;

// // HX8399 1080x1920 固定分辨率参数。
// const int k_lcd_h_res = 1080;
// const int k_lcd_v_res = 1920;

// // JD9365 800*1280 竖屏固定分辨率参数。
// const int k_lcd_h_res = 800;
// const int k_lcd_v_res = 1280;

const int k_lcd_h_res = 1920;
const int k_lcd_v_res = 1080;


// MIPI DSI 走线与 PHY 固定参数。
static const gpio_num_t k_mipi_en_io = GPIO_NUM_20;
static const gpio_num_t k_mipi_pwm_io = GPIO_NUM_21;
const gpio_num_t k_mipi_rst_io = GPIO_NUM_29;
static const int k_mipi_ldo_chan = 3;
static const int k_mipi_ldo_mv = 2500;
// static const int k_mipi_lane_num = 2;
// static const int k_mipi_lane_mbps = 1000;
// static const int k_mipi_bus_id = 0;

// 初始化 MIPI 相关 GPIO（电源/背光/复位）。
static esp_err_t mipi_gpio_init(void)
{
    gpio_config_t gpio_cfg = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = 0,
        .pull_up_en = 0,
    };

    if (k_mipi_en_io != GPIO_NUM_NC) {
        gpio_cfg.pin_bit_mask = (1ULL << k_mipi_en_io);
        ESP_RETURN_ON_ERROR(gpio_config(&gpio_cfg), TAG, "EN gpio_config failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(k_mipi_en_io, 1), TAG, "EN gpio_set_level failed");
    }

    if (k_mipi_pwm_io != GPIO_NUM_NC) {
        gpio_cfg.pin_bit_mask = (1ULL << k_mipi_pwm_io);
        ESP_RETURN_ON_ERROR(gpio_config(&gpio_cfg), TAG, "PWM gpio_config failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(k_mipi_pwm_io, 1), TAG, "PWM gpio_set_level failed");
    }

    if (k_mipi_rst_io != GPIO_NUM_NC) {
        gpio_cfg.pin_bit_mask = (1ULL << k_mipi_rst_io);
        ESP_RETURN_ON_ERROR(gpio_config(&gpio_cfg), TAG, "RST gpio_config failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(k_mipi_rst_io, 1), TAG, "RST gpio_set_level failed");
    }

    return ESP_OK;
}

// LCD/MIPI 初始化入口（只做面板与总线配置）。
esp_err_t GUI_LCD_Initial(void)
{
    esp_err_t ret = ESP_OK;
    esp_lcd_panel_handle_t panel_handle = NULL;

    // LDO 通道只初始化一次，避免重复申请。
    static esp_ldo_channel_handle_t s_phy_pwr_chan = NULL;
    esp_lcd_dsi_bus_handle_t dsi_bus = NULL;

    ret = mipi_gpio_init();
    ESP_RETURN_ON_ERROR(ret, TAG, "MIPI GPIO init failed");

    if (!s_phy_pwr_chan) {
        esp_ldo_channel_config_t ldo_cfg = {
            .chan_id = k_mipi_ldo_chan,
            .voltage_mv = k_mipi_ldo_mv,
        };
        ret = esp_ldo_acquire_channel(&ldo_cfg, &s_phy_pwr_chan);
        ESP_RETURN_ON_ERROR(ret, TAG, "DSI PHY power failed");
    }

    esp_lv_adapter_tear_avoid_mode_t tear_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DOUBLE_FULL;
    // 根据撕裂规避模式计算所需的帧缓冲数量。
    uint8_t num_fbs = esp_lv_adapter_get_required_frame_buffer_count(tear_mode, ESP_LV_ADAPTER_ROTATE_0);

    // 创建 DSI 总线与 DBI IO，并初始化 JD9365 面板驱动。
    esp_lcd_dsi_bus_config_t bus_config = {
        .bus_id = 0,
        .num_data_lanes = 2,
        .phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT,
        // .lane_bit_rate_mbps = 1500,
        // .lane_bit_rate_mbps = 1000,
        // .lane_bit_rate_mbps = 1113.75, // 按照乐鑫的公式算出的值
        // .lane_bit_rate_mbps = 1044.140625,
        //.lane_bit_rate_mbps = 1280.8125,
        .lane_bit_rate_mbps = 891,
    };
    ret = esp_lcd_new_dsi_bus(&bus_config, &dsi_bus);
    ESP_RETURN_ON_ERROR(ret, TAG, "esp_lcd_new_dsi_bus error");

    // esp_lcd_dbi_io_config_t dbi_config = {
    //     .virtual_channel = 0,
    //     .lcd_cmd_bits = 8,
    //     .lcd_param_bits = 8,
    // };
    // ret = esp_lcd_new_panel_io_dbi(dsi_bus, &dbi_config, &g_panel_io_handle);
    // ESP_RETURN_ON_ERROR(ret, TAG, "esp_lcd_new_panel_io_dbi error");

    // 配置 DPI 时序与像素格式；这些参数必须与面板规格书一致
    esp_lcd_dpi_panel_config_t dpi_config = {
        .virtual_channel = 0,
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = 74.25, // 其实这是像素时钟频率，单位MHz  ，30hz刷新率标准
        // .dpi_clock_freq_mhz = 69.609375,
        // .dpi_clock_freq_mhz = 60,
        // 20hz 49.82272
        // 30HZ填74.73408
        .in_color_format  = LCD_COLOR_FMT_RGB888,             // 输入像素格式
        .out_color_format = LCD_COLOR_FMT_RGB888,
        .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB888, // <--- 必须显式指定！ 
        .num_fbs = num_fbs, // 双缓冲区
        .video_timing = {
            .h_size = k_lcd_h_res,
            .v_size = k_lcd_v_res,
            .hsync_back_porch  = 148,
            .hsync_pulse_width = 44,
            .hsync_front_porch = 88,
            .vsync_back_porch  = 36,
            .vsync_pulse_width = 5,
            .vsync_front_porch = 4,                     
        },
        .flags.use_dma2d = 1,
        .flags.disable_lp = true, // 强制数据通道和时钟通道保持在 高速（High Speed, HS） 状态
    };


    // 创建 DPI 面板并完成初始化，使面板进入可显示状态
    esp_lcd_new_panel_dpi(dsi_bus, &dpi_config, &panel_handle);
    esp_lcd_panel_init(panel_handle);

    // LT8911 转接芯片已由外部 MCU 初始化，ESP32-P4 只负责送视频流,下面两行不需要
    esp_lcd_panel_reset(panel_handle);
    esp_lcd_panel_disp_on_off(panel_handle, true);
    // ESP_LOGI(TAG, "Output MIPI_DSI_PATTERN_BAR_VERTICAL");
    // // 直接输出内置测试图案
    // ESP_ERROR_CHECK(esp_lcd_dpi_panel_set_pattern(panel_handle, MIPI_DSI_PATTERN_BAR_VERTICAL)); 
    // while (1)
    // {
    //     vTaskDelay(pdMS_TO_TICKS(2000));
    // }

    // panel_handle = JD9365_Init(g_panel_io_handle, dsi_bus);
    if (!panel_handle) {
        ESP_LOGE(TAG, "Panel init failed");
        return ESP_FAIL;
    }

    g_panel_handle = panel_handle;

    return ESP_OK;
}

// LVGL 初始化入口（适配器注册 + 启动任务）。
esp_err_t GUI_LVGL_Initial(void)
{
    esp_err_t ret;
    static bool s_lvgl_adapter_inited = false;

    // LVGL 依赖已初始化的面板句柄。
    if (!g_panel_handle) {
        ESP_LOGE(TAG, "Panel not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (!s_lvgl_adapter_inited) {
        esp_lv_adapter_config_t adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
        adapter_cfg.task_stack_size = 32 * 1024; // 增大栈至 32KB
        adapter_cfg.stack_in_psram = true;       // 将任务栈放入 PSRAM
        adapter_cfg.task_core_id = 1;            // 固定在核心 1 运行（视具体芯片而定，P4/S3 建议固定）
        adapter_cfg.task_priority = 5;           // 保持默认或根据系统负载适当调整
        ret = esp_lv_adapter_init(&adapter_cfg);
        ESP_RETURN_ON_ERROR(ret, TAG, "esp_lv_adapter_init failed");
        s_lvgl_adapter_inited = true;
    }

    // 向 LVGL 适配器注册面板并启动任务。
    esp_lv_adapter_display_config_t disp_cfg =
        ESP_LV_ADAPTER_DISPLAY_MIPI_DEFAULT_CONFIG(
            g_panel_handle,
            g_panel_io_handle,
            k_lcd_h_res,
            k_lcd_v_res,
            ESP_LV_ADAPTER_ROTATE_0
        );
    // 默认宏通常是 DEFAULT_MIPI_DSI TRIPLE_PARTIAL，必须手动覆盖
    disp_cfg.tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DOUBLE_FULL;
    // 1. 设置全屏高度，获取全屏画布
    disp_cfg.profile.buffer_height = k_lcd_h_res; 
    // 2. 设置 PSRAM 与双缓冲要求
    disp_cfg.profile.use_psram = true;              // 绘制缓冲放入 PSRAM
    disp_cfg.profile.require_double_buffer = true;  // 全屏双缓冲
    g_lvgl_display = esp_lv_adapter_register_display(&disp_cfg);
    if (!g_lvgl_display) {
        ESP_LOGE(TAG, "esp_lv_adapter_register_display failed");
        return ESP_FAIL;
    }
    ret = esp_lv_adapter_start();
    vTaskDelay(pdMS_TO_TICKS(100));

    ESP_RETURN_ON_ERROR(ret, TAG, "esp_lv_adapter_start failed");

    return ESP_OK;
}


// 仅控制面板休眠/唤醒，不影响 LVGL。
void GUI_TFT_LCD_SetErP_OnOff(bool state)
{
    if (g_panel_handle) {
        esp_lcd_panel_disp_on_off(g_panel_handle, state);
    }
}
