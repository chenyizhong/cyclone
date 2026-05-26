
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP 
 * @author StoneTang(流程与使用)，wushengwen(开机动画)
 * @date 2025-12-10
 * @version N/A
 * @property ：开机动画与初始 UI 流程
—————————————————————————————————————————————————————————————————————————————————*/
#include "Common.h"
#include "esp_lv_adapter.h"
#include <stdio.h>
#include <sys/stat.h>
#include "sdmmc_cmd.h"
#include "TFT_LCD_JPEG.h"

extern bool is_gui_playing;
const static char *TAG =   "ConsoleAPP_Initial";
extern sdmmc_card_t *card;
extern lv_display_t *g_lvgl_display;
static void log_file_info(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) {
        ESP_LOGE("FILE", "stat failed: %s", path);
        return;
    }
    ESP_LOGI("FILE", "file ok: %s (size=%ld)", path, (long)st.st_size);

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        ESP_LOGE("FILE", "fopen failed: %s", path);
        return;
    }
    fclose(fp);
}

// 测试读取文件（验证 SD/FATFS 读链路与 DMA buffer）
static void test_read_file(const char *path)
{
    ESP_LOGI("TEST", "==== test file: %s ====", path); // 打印测试文件路径

    FILE *fp = fopen(path, "r"); // 打开文件
    if (!fp) { // 打开失败
        ESP_LOGE("TEST", "fopen failed"); // 打印错误
        return; // 直接返回
    }

    // 给 stdio 一个 DMA-capable buffer（关键）
    size_t io_buf_size = 4096; // 先用 4K，稳定后可加
    uint8_t *io_buf = heap_caps_malloc(io_buf_size, MALLOC_CAP_DMA); // 申请 DMA buffer
    if (!io_buf) { // 申请失败
        ESP_LOGE("TEST", "malloc io_buf failed"); // 打印错误
        fclose(fp); // 关闭文件
        return; // 直接返回
    }

    setvbuf(fp, (char *)io_buf, _IOFBF, io_buf_size); // 绑定 DMA buffer 给 stdio
    ESP_LOGI("TEST", "stdio buf=%p size=%d", io_buf, io_buf_size); // 打印缓冲区信息

    // 实际读缓冲（可以不是 DMA）
    uint8_t read_buf[1024]; // 读取缓冲区
    size_t total = 0; // 累计读取字节数

    while (1) { // 持续读取直到 EOF 或错误
        size_t r = fread(read_buf, 1, sizeof(read_buf), fp); // 读取一块数据
        if (r > 0) { // 实际读取到数据
            total += r; // 累加读取总量
            if ((total & 0xFFFF) == 0) { // 每 64KB 打一次
                ESP_LOGI("TEST", "read %u bytes", total); // 打印读进度
            }
        }

        if (r < sizeof(read_buf)) { // 未读满，可能 EOF 或错误
            if (feof(fp)) { // 已到文件末尾
                ESP_LOGI("TEST", "EOF reached, total=%u", total); // 打印总量
            } else { // 发生读取错误
                ESP_LOGE("TEST", "read error at %u", total); // 打印错误位置
            }
            break; // 结束循环
        }
    }

    fclose(fp); // 关闭文件
    free(io_buf); // 释放 DMA buffer
    ESP_LOGI("TEST", "==== test done ===="); // 打印测试结束
}


// 初始页面主流程：播放开机动画与语音、初始化 UI、检查 SD 状态
uint8_t ConsoleAPP_Initial(void)
{
    size_t psram_total  = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    size_t psram_free   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    printf("PSRAM total=%u, free=%u, largest_block=%u\n",
           (unsigned)psram_total,
           (unsigned)psram_free,
           (unsigned)psram_largest);
    ESP_LOGI(TAG, "SCREEN_ID_Initial"); // 打印初始化页面日志
    uint8_t Output = DEMO_NA; // 默认输出状态
    if (sdcard_is_mounted()) { // SD 已挂载时检查状态
        esp_err_t st = sdmmc_get_status(card);// 观察sd卡是否掉电
        ESP_LOGI("TEST", "sdmmc_get_status = %s", esp_err_to_name(st)); // 打印状态
    } else { // SD 未挂载
        ESP_LOGW("TEST", "SD card not mounted, skip sdmmc_get_status"); // 打印跳过提示
    }

    esp_lv_adapter_set_dummy_draw(g_lvgl_display, true);
    is_gui_playing = true;
    GUI_Play_Video(MOUNT_POINT"/Start_Video_Part0_1920_1072.mjpeg",0,30);   
    while (is_gui_playing) {              // 或 while(mjpeg_play_task_handle != NULL)
        vTaskDelay(pdMS_TO_TICKS(50));
    } 
    is_gui_playing = true;
    GUI_Play_Video(MOUNT_POINT"/Start_Video_Part1_1920_1072.mjpeg",0,30);    
    while (is_gui_playing) {              // 或 while(mjpeg_play_task_handle != NULL)
        vTaskDelay(pdMS_TO_TICKS(50));
    } 
    esp_lv_adapter_set_dummy_draw(g_lvgl_display, false);

    if (esp_lv_adapter_lock(-1) == ESP_OK) // 获取 LVGL 锁
    {
        ESP_LOGI("ui_init", "esp_lv_adapter_lock "); 
        ui_init(); // 初始化 LVGL UI
        esp_lv_adapter_unlock(); // 释放 LVGL 锁
        ESP_LOGI("ui_init", "esp_lv_adapter_lock "); 
    }else{
        ESP_LOGE("ui_init", "esp_lv_adapter_lock fail "); 
    }

    // LCD UI初始化
    ESP_LOGI("init console", "esp_lv_adapter_lock "); 
    
    ESP_LOGI("main", "ui_init finish"); // 打印初始化完成日志
    while (Output == DEMO_NA) // 等待下一页面状态
    {
        Output = DEMO_HOME; // 默认进入 Home
    }
    return Output; // 返回下一状态
}
