
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP  子程序 
 * @author StoneTang(流程与使用)，Xiahui(音视频)
 * @date 2025-12-10
 * @version N/A
 * @property ：视频演示播放流程
—————————————————————————————————————————————————————————————————————————————————*/

#include "Common.h"
#include "esp_lv_adapter.h"
#include "TFT_LCD_JPEG.h"
const static char *TAG =   "ConsoleAPP_Video";
extern lv_display_t *g_lvgl_display;
bool is_gui_playing = false;
// 视频演示流程：暂停 LVGL 刷新、播放视频、按键或结束返回 Home
uint8_t ConsoleAPP_Video_Demo(void)
{
    ESP_LOGI(TAG, "SCREEN_ID_Video"); // 打印视频页面日志
    uint8_t Output = DEMO_NA; // 默认输出状态

    size_t psram_total  = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    size_t psram_free   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    printf("PSRAM total=%u, free=%u, largest_block=%u\n",
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)psram_largest);


    // TFT_Display_Change_Page(SCREEN_ID_AGE_SET_SCREEN);
    esp_lv_adapter_set_dummy_draw(g_lvgl_display, true);

    TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/1matrix_1920_1072.pcm", INVALID_AUDIO, false); // 语音播报 
    // for (int idx = 0; idx <= 59; idx++)// 切成60份播也不是办法，p4可能一帧jpeg最大500k就很极限了
    // {
    //     char video_path[64];
    //     snprintf(video_path, sizeof(video_path), MOUNT_POINT"/matrix_1920_1072_%03d.mjpeg", idx);
    //     is_gui_playing = true;
    //     GUI_Play_Video(video_path, 0);
    //     while (is_gui_playing) {              // 或 while(mjpeg_play_task_handle != NULL)
    //         vTaskDelay(pdMS_TO_TICKS(10));
    //     }
    // }
    is_gui_playing = true;
    GUI_Play_Video(MOUNT_POINT"/matrix_1920_1072.mjpeg", 0,15);
    while (is_gui_playing) {              // 或 while(mjpeg_play_task_handle != NULL)
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    TFT_LCD_JPEG_Stop_Frames_Playback();
    esp_lv_adapter_set_dummy_draw(g_lvgl_display, false);

    Output = DEMO_HOME;
    return Output; // 返回下一状态
}
