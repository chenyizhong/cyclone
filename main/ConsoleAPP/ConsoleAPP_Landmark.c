
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP  子程序 
 * @author StoneTang(流程与使用)，wushengwen(lvgl ui及其使用)
 * @date 2025-12-10
 * @version N/A
 * @property ：地标演示页面与按键切换流程
—————————————————————————————————————————————————————————————————————————————————*/
/** @brief 组件 *.h 头文件 放置区 */ 
#include "Common.h"
#include "Keypad_ATCMD_Parse_String.h"
// #include "ConsoleKey.h"
/** @brief 组件内部 宏/数组 定义*/
#define LANDMARKS_MAX_INDEX       (1)              // 当前素材数量上限
#define LANDMARK_IDLE_AUTOPLAY_MS (10 * 60 * 1000)  // 超过 10 分钟无按键后才进入自动轮播

/** @brief 组件全局变量*/

const static char *TAG =   "ConsoleAPP_Landmark";
/**
 * @brief 根据按键调整地标索引
 * @param key_code   按键值
 * @param index 当前索引指针，范围 0~LANDMARKS_MAX_INDEX
 */
// 根据按键调整地标索引（左减右加）
static void Landmarks_Adjust_Index(uint8_t key_code, uint8_t *index)
{
    if (index == NULL) // 空指针保护
    {
        return; // 直接返回
    }

    switch (key_code) // 根据按键调整索引
    {
        case KF_ATM4:
        case KF_ATM8:
        case KF_DOWN:
        case KF_SLOW:
        {
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", DOWN_AUDIO, false); // 运动语音播报
            if (*index > 0) // 防止越界
            {
                --(*index); // 左移索引
            }
            break;
        }
        case KF_ATM6:
        case KF_ATM2:
        case KF_UP:
        case KF_FAST:
        {
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", UP_AUDIO, false); // 运动语音播报
            if (*index < LANDMARKS_MAX_INDEX) // 防止越界
            {
                ++(*index); // 右移索引
            }
            break;
        }
        default:
            break;
    }
}

/**
 * @brief Console APP 地标演示流程
 * @note  先加载地标选择界面 -> 根据按键/自动轮播切换图片 -> 达到最后一个后跳转到视频
 *        - 左键：索引减 1（不低于 0）
 *        - 右键：索引加 1（不超过 LANDMARKS_MAX_INDEX）
 *        - 长时间（默认 10 分钟）无按键后再开始自动轮播
 * @return 下一阶段枚举值
 */
// 地标演示流程：加载页面、按键切图、STOP 返回 Home
uint8_t ConsoleAPP_Landmark_Demo(void)
{
    ESP_LOGI(TAG, "SCREEN_ID_LANDMARKS"); // 打印进入地标页面日志
    TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", LANDMARKS_AUDIO, true); // 景点语音播报
    TFT_Display_Change_Page(Landmarks_Select_Screen); // 切换到地标选择页

    uint8_t Output = DEMO_NA; // 默认输出状态
    uint8_t i = 0;                         // 当前地标索引
    uint32_t last_auto_switch = xTaskGetTickCount(); // 最近一次自动轮播切换时间
    uint32_t last_activity = xTaskGetTickCount();    // 最近一次按键/互动时间
    (void)last_activity;
    // 先显示一次，确保界面初始化
    TFT_Landmarks_Select_Screen_Change(i); // 刷新初始地标
    ESP_LOGI(TAG, "TFT_Landmarks_Select_Screen_Change 0"); // 打印进入地标页面日志
    while (Output == DEMO_NA) // 主循环等待按键
    {
        // 预留：按键到货后，改为实时读取真正的按键值
        // console_key_t key_code = ConsoleAPP_GetKey(); // 读取按键
        uint8_t key_code = Keypad_Code_Get();// 按键已到货
        if (key_code != KF_NA) // 有按键输入
        {
            if (key_code == KF_STOP ) // STOP 返回 Home
            {
                Output = DEMO_HOME; // 长按/模拟 STOP 返回首页
            }
            else
            {
                Landmarks_Adjust_Index(key_code, &i); // 根据按键调整索引
                TFT_Landmarks_Select_Screen_Change(i); // 刷新地标界面
                last_auto_switch = xTaskGetTickCount(); // 按键操作后重置自动轮播计时
                last_activity = last_auto_switch;       // 记录有按键行为
                
            }
        }
        else
        {

        }
        key_code = KF_NA;    // 清空按键值
        vTaskDelay(pdMS_TO_TICKS(100));      // 小步等待，既保留响应性又降低 CPU 占用
    }

    return Output; // 返回下一状态
    
}
