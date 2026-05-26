/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP 主入口
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：系统启动与外设初始化入口
—————————————————————————————————————————————————————————————————————————————————*/
#include "Common.h"
#include "esp_err.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "soc/gpio_num.h"


#define LCD_DISPLAY_BSP_EN_GPIO         (GPIO_NUM_20)
#define LCD_DISPLAY_BSP_PWM_GPIO        (GPIO_NUM_21)
#define LCD_DISPLAY_BSP_RST_GPIO        (GPIO_NUM_NC)
esp_err_t lcd_display_bsp_gpio_init(void)
{
    esp_err_t ret;

    gpio_config_t En_GPIO_Config =
    {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << LCD_DISPLAY_BSP_EN_GPIO),
        .pull_down_en = 0,                  //disable pull-down mode
        .pull_up_en = 0,                    //disable pull-up mode
    };

    ret = gpio_config(&En_GPIO_Config);
    if (ret != ESP_OK) {
        // 处理错误
        printf("GPIO配置失败: %d\n", ret);
    }

    ret = gpio_set_level(LCD_DISPLAY_BSP_EN_GPIO, 1);
    if (ret != ESP_OK) {
        // 处理错误
        printf("GPIO设置电平失败: %d\n", ret);
    }

    gpio_config_t PWM_GPIO_Config =
    {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << LCD_DISPLAY_BSP_PWM_GPIO),
        .pull_down_en = 0,                  //disable pull-down mode
        .pull_up_en = 0,                    //disable pull-up mode
    };

    ret = gpio_config(&PWM_GPIO_Config);
    if (ret != ESP_OK) {
        // 处理错误
        printf("GPIO配置失败: %d\n", ret);
    }

    ret = gpio_set_level(LCD_DISPLAY_BSP_PWM_GPIO, 1);
    if (ret != ESP_OK) {
        // 处理错误
        printf("GPIO设置电平失败: %d\n", ret);
    }

    // gpio_config_t RST_GPIO_Config =
    // {
    //     .intr_type = GPIO_INTR_DISABLE,
    //     .mode = GPIO_MODE_OUTPUT,
    //     .pin_bit_mask = (1ULL << LCD_DISPLAY_BSP_RST_GPIO),
    //     .pull_down_en = 0,                  //disable pull-down mode
    //     .pull_up_en = 0,                    //disable pull-up mode
    // };

    // ret = gpio_config(&RST_GPIO_Config);
    // if (ret != ESP_OK) {
    //     // 处理错误
    //     // printf("GPIO配置失败: %d\n", ret);
    // }

    // ret = gpio_set_level(LCD_DISPLAY_BSP_RST_GPIO, 1);
    // if (ret != ESP_OK) {
    //     // 处理错误
    //     // printf("GPIO设置电平失败: %d\n", ret);
    // }
    return ret;
}
#define SAFETY_KEY GPIO_NUM_36   // lcb safety
#define POWER_EN GPIO_NUM_11
// static const char *TAG = "Main";  // 日志标签
// 应用入口：初始化外设与进入 ConsoleAPP 主循环
void app_main(void)
{
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,  // 禁用中断
        .pin_bit_mask = (1ULL << GPIO_NUM_35), // 选择 GPIO35
        .mode = GPIO_MODE_OUTPUT, // 配置为输出
        .pull_down_en = GPIO_PULLDOWN_DISABLE, // 禁用下拉
        .pull_up_en = GPIO_PULLUP_DISABLE, // 禁用上拉
    };
    gpio_config(&io_conf); // 应用 GPIO 配置
    // 设置GPIO为高电平 
    gpio_set_level(GPIO_NUM_35, 1); // 输出高电平，关闭buzzer蜂鸣器

    io_conf.pin_bit_mask = (1ULL << SAFETY_KEY); // 安全开关 GPIO36
    io_conf.mode = GPIO_MODE_INPUT, // 配置为 in
    gpio_config(&io_conf);  // 应用配置
    ESP_LOGI("Main", "SAFETY_KEY status %d", gpio_get_level(SAFETY_KEY)); // 打印安全开关状态
    
    gpio_config_t GPIO_Config =  // 电源使能脚配置
    {
        .intr_type = GPIO_INTR_DISABLE,     //disable interrupt
        .mode = GPIO_MODE_OUTPUT,           //set as output mode
        .pin_bit_mask = (1ULL << POWER_EN) ,
        .pull_down_en = 0,                  //disable pull-down mode
        .pull_up_en = 0,                    //disable pull-up mode
    };
    gpio_config(&GPIO_Config); // 应用 GPIO 配置
    gpio_set_level(POWER_EN, 1); // 输出使能电平
    vTaskDelay(pdMS_TO_TICKS(10)); // 等待电源稳定
    System_Config_Initial();// 配置了中断唤醒Pin，配置了subboard的i2c
    Media_Player_Init();// 初始化音频i2s与内置解码器，等esp_codec_dev，要等subboard初始化i2c，当前板子共用一个i2c
    static HAL_LCB_Config_t lcb_config;// 上机台前打开下面注释即可，用来给马达控制板的485串口初始化的
    LCB_Config_Default_Init(&lcb_config); // 默认配置 485 串口参数
    LCB_Initial(&lcb_config); // 初始化 LCB 485 串口
    LCB_TM_Service_Start(0xFF, 500); // TM 线程：初始化完成后开始心跳

    sdcard_init();// 初始化 sd卡 ，log中会显示sd卡相关文件和数据

    HAL_System_Boot_Status_e Boot_Status = System_HAL_PM_Boot_Status_Get(); // 获取当前上电/唤醒状态
    ESP_LOGI("Main", "Boot status %d", Boot_Status); // 打印启动状态

    // 使能 MIPI DSI PHY 供电（内部 LDO 输出 2.5V），让 PHY 从断电态进入可初始化状态
    // example_bsp_enable_dsi_phy_power();
    // 配置并拉高面板相关 GPIO：电源使能、背光 PWM 使能、复位脚（保证面板上电后被释放）
    lcd_display_bsp_gpio_init();
    
    size_t psram_total  = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    size_t psram_free   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    printf("PSRAM total=%u, free=%u, largest_block=%u\n",
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)psram_largest);

    lv_fs_driver_init();
    usb_ota_host_start();// 初始化usb u盘
    // 初始化 14 寸屏：创建 DSI 总线、配置 DPI 时序并启动面板输出（含测试图）
    GUI_LCD_Initial();
    psram_total  = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    psram_free   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    printf("PSRAM total=%u, free=%u, largest_block=%u\n",
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)psram_largest);    
           
    // extern esp_lcd_panel_handle_t g_panel_handle;
    // if (g_panel_handle) {
    //     const mipi_dsi_pattern_type_t patterns[] = {
    //         MIPI_DSI_PATTERN_BAR_VERTICAL,
    //         MIPI_DSI_PATTERN_BAR_HORIZONTAL,
    //         MIPI_DSI_PATTERN_BER_VERTICAL,
    //         MIPI_DSI_PATTERN_NONE,
    //     };
    //     size_t pattern_idx = 0;
    //     while (1) {
    //         esp_lcd_dpi_panel_set_pattern(g_panel_handle, patterns[pattern_idx]);
    //         pattern_idx = (pattern_idx + 1) % (sizeof(patterns) / sizeof(patterns[0]));
    //         vTaskDelay(pdMS_TO_TICKS(2000));
    //     }
    // }

    GUI_LVGL_Initial();// 初始化 LVGL
    vTaskDelay(pdMS_TO_TICKS(50));// 不加延时，可能会导致adapter拿锁失败，待证实
    psram_total  = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    psram_free   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    printf("PSRAM total=%u, free=%u, largest_block=%u\n",
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)psram_largest); 
    


    // 初始化物理按键
    HAL_Keypad_Config_t Keypad_Config = (HAL_Keypad_Config_t){
    .RMT.Enable = true,
    .RMT.Input_IO[0] = GPIO_NUM_0, // RMT#1 -- 预留，暂无硬件
    .RMT.Input_IO[1] = GPIO_NUM_4, // RMT#2
    .RMT.Input_IO[2] = GPIO_NUM_2, // RMT#3
    .RMT.Input_IO[3] = GPIO_NUM_3, // RMT#4 -- 预留，暂无硬件

    .Channel[KEY_CHN_1] = KEY_SRC_RMT_0,
    .Channel[KEY_CHN_2] = KEY_SRC_RMT_1,
    .Channel[KEY_CHN_3] = KEY_SRC_RMT_2,
    .Channel[KEY_CHN_4] = KEY_SRC_RMT_3,
    .Channel[KEY_CHN_5] = KEY_SRC_SUBBOARD,
    };
    Keypad_Initial(&Keypad_Config);       
    while (1)
    {            
        ConsoleAPP_Main(); // 进入 ConsoleAPP 主流程
    }

}
