
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP Home 主页 
 * @author StoneTang(流程与使用)
 * @date 2025-12-10
 * @version N/A
 * @property ：Home 页面流程与入口跳转
—————————————————————————————————————————————————————————————————————————————————*/
#include "Common.h"
#include "Keypad_ATCMD_Parse_String.h"
#include "esp_lv_adapter.h"

extern lv_display_t *g_lvgl_display;

bool isGoStart = false;

const static char *TAG =   "ConsoleAPP_Home";

// Home 页面主流程：切屏、检测 OTA、根据按键进入各 Demo
uint8_t ConsoleAPP_Home_Demo(void)
{

    size_t psram_total  = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    size_t psram_free   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    printf("PSRAM total=%u, free=%u, largest_block=%u\n",
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)psram_largest);

    uint8_t Output = DEMO_NA; // 默认输出状态
    ESP_LOGI(TAG, "SCREEN_ID_HOME_SCREEN"); // 打印 Home 页面日志
    TFT_Display_Change_Page(Home_Screen); // 切换到 Home
    TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", MONITOR_AUDIO, false);
    // MSC OTA 检测：仅在魔术字为 0 且 /usb 下存在 OTA 文件时进入 OTA 页面
    usb_ota_magic_init(); // 初始化 OTA 魔术字
    uint16_t ota_magic = usb_ota_magic_get(); // 读取魔术字
    if (ota_magic == USB_OTA_MAGIC_FAIL) { // 上次失败则本次跳过
        ESP_LOGW(TAG, "Last OTA failed, skip this boot"); // 打印跳过提示
    } else if (ota_magic != USB_OTA_MAGIC_SUCCESS) { // 非成功状态则尝试检测 U 盘
        if (usb_ota_host_start() == ESP_OK) { // 启动 USB Host 成功
            bool has_file = false; // OTA 文件是否存在
            usb_ota_has_ota_file(&has_file); // 检查 OTA 文件
            if (has_file) { // 有 OTA 文件则进入 OTA 页面
                return DEMO_OTA; // 直接跳转到 OTA
            } else { // 无 OTA 文件
                ESP_LOGE(TAG, "OTA file missing"); // 打印缺失提示
            }
        } else { // 启动 USB Host 失败
            ESP_LOGE(TAG, "USB host start failed, skip OTA"); // 打印失败提示
        }
    } else { // 已成功 OTA
        ESP_LOGI(TAG, "Magic=0x%04x, OTA skip", ota_magic); // 打印跳过提示
    }

    ESP_LOGI(TAG, "usb_ota_magic_init skip"); // 打印跳过提示
    while (Output == DEMO_NA) // 等待用户输入
    {
        // console_key_t key_code = ConsoleAPP_GetKey(); // 读取按键
        uint8_t key_code = Keypad_Code_Get();
        switch (key_code) // 根据按键切换页面
        {
            case KF_Number_2:
            case KF_ATM3:            
                // 进入 Workout（非 quick start）
                isGoStart = false;
                Output = DEMO_WORKOUT; // 进入 Workout
                break;
            case KF_Number_1:
            case KF_ATM2:
                // Landmark 流程入口
                Output = DEMO_LANDMARK; // 进入 Landmark
                break;
            case KF_Number_3:
            case KF_ATM4:
                // 视频演示入口
                TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm",SIMPLE_DISPLAY_MODE_AUDIO, false); // 语音播报
                Output = DEMO_VIDEO; // 进入 Video
                break;
            case KF_ATM8:
            case KF_START:
                // Home 上按 START 进入 Workout：触发 quick start（进入 workout 后自动走一次 START）
                isGoStart = true;
                Output = DEMO_WORKOUT; // 进入 Workout
                TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", GO_AUDIO, false); // 语音播报                                      // 等待语音起播
                break;

            case KF_ATM1:
                // 取消静音
                TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", UNMUTED_AUDIO, true);
                // codex todo 
            case KF_ATM5:
                // 静音
                TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", MUTED_AUDIO, true);
                // codex todo 
            default:
                break;
        }
        key_code = KF_NA; // 清空按键值
        vTaskDelay(pdMS_TO_TICKS(100)); // 小睡，避免空转
    }
    return Output; // 返回下一状态
}


