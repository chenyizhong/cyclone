/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP 主程序 
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：Console APP 主流程调度与页面切换入口
—————————————————————————————————————————————————————————————————————————————————*/

/** @brief 组件 *.h 头文件 放置区 */ 
#include "Common.h"
#include "ConsoleAPP_Main.h"
/** @brief 组件全局变量*/
RTC_NOINIT_ATTR uint8_t Main_Stage; // 睡眠不丢失的变量

const static char * TAG = "ConsoleAPP_Main";
RTC_NOINIT_ATTR volatile uint8_t RTC_Main_Stage_Save;


// 保存当前固件版本（占位）
void Save_Firmware_Version(void)
{
    char current_version_string[30] = {0}; // 预留当前版本字符串缓存
    (void)current_version_string;

    ESP_LOGI(TAG, "Firmware Ver: %s", Firmware_Version); // 打印当前固件版本
}

// 检查固件版本（占位）
bool Check_Firmware_Version(void)
{
    char saved_ver[30] = {0}; // 预留已保存版本号缓存
    char current_version_string[30] = {0}; // 预留当前版本号缓存
    (void)saved_ver;
    (void)current_version_string;

    return false; // 当前占位实现：默认不通过
}


/** ——————————————————————————————————————————————————————————————————————————————
 * @brief ConsoleAPP UI层  主函数，控制各个界面流程的状态流转
 * @param   NA
 * @return  NA
—————————————————————————————————————————————————————————————————————————————————*/
// ConsoleAPP 主循环：按状态切换各 Demo 页面
void ConsoleAPP_Main(void)
{
    
    Main_Stage = DEMO_INIT; // 初始化主流程状态

    while (Main_Stage!=0xff) // 主循环：0xff 作为退出标记
    {
        switch (Main_Stage) // 根据状态切换到不同演示页面
        {
            case 0:
                ESP_LOGI(TAG, "ConsoleAPP_Initial"); // 日志提示进入初始化页面
                Main_Stage = ConsoleAPP_Initial(); // 执行初始化并返回下一状态
                break;
            case 1:
                ESP_LOGI(TAG, "ConsoleAPP_Home_Demo"); // home 页面
                Main_Stage = ConsoleAPP_Home_Demo(); // 执行 home 页面并返回下一状态
                break;
            case 2:
                ESP_LOGI(TAG, "ConsoleAPP_Workout_Demo"); // 运动功能演示
                Main_Stage = ConsoleAPP_Workout_Demo(); // 执行 workout 页面并返回下一状态
                break;
            case 3:
                ESP_LOGI(TAG, "ConsoleAPP_Video_Demo"); // 音视频演示
                Main_Stage = ConsoleAPP_Video_Demo(); // 执行 video 页面并返回下一状态
                // Main_Stage = ConsoleAPP_Home_Demo(); // 执行 home 页面并返回下一状态
                break;
            case 4:
                ESP_LOGI(TAG, "ConsoleAPP_Landmark_Demo"); // 图片演示
                Main_Stage = ConsoleAPP_Landmark_Demo(); // 执行 landmark 页面并返回下一状态
                break;
            case 5:
                ESP_LOGI(TAG, "ConsoleAPP_OTA_Demo"); // OTA u 盘演示
                Main_Stage = ConsoleAPP_OTA_Demo(); // 执行 OTA 流程，成功重启/失败返回下一状态
                break;
        }
        vTaskDelay(pdMS_TO_TICKS(100)); // 给其他任务时间片，避免空转
    }
}
