/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP OTA 子程序
 * @author StoneTang(流程与使用)，Hanzheng(lvgl ui及其使用)
 * @date 2025-12-10
 * @version N/A
 * @property ：USB OTA 页面流程与进度展示
—————————————————————————————————————————————————————————————————————————————————*/
#include "Common.h"
#include "usb_ota_helper.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_msc_ota.h"

static const char *TAG = "ConsoleAPP_OTA";
static TaskHandle_t s_ota_ui_task_handle = NULL; // OTA UI 刷新任务句柄
static volatile bool s_ota_ui_task_run = false; // OTA UI 刷新任务运行标志

// 进度值钳制：确保进度在 0~100 之间
static uint8_t ota_progress_clamp(uint8_t progress)
{
    return (progress > 100) ? 100 : progress; // 超过 100 则钳制到 100
}

// 刷新 OTA 进度 UI（统一入口）
static void ota_progress_set(uint8_t progress)
{
    TFT_USB_Updata_Progress(ota_progress_clamp(progress)); // 刷新 UI 进度显示
}

// OTA 进度 UI 刷新任务：每秒刷新一次，避免写入循环过快导致 UI 刷新过频
static void ota_ui_progress_task(void *arg)
{
    uint8_t last_progress = 0; // 记录上一次显示的进度
    (void)arg;
    while (s_ota_ui_task_run) { // 任务运行时循环
        uint8_t progress = usb_ota_get_progress(); // 获取当前进度
        if (progress != last_progress) { // 仅在变化时刷新 UI
            ota_progress_set(progress); // 刷新进度显示
            last_progress = progress; // 记录新进度
            
        }
        vTaskDelay(pdMS_TO_TICKS(1000)); // 每秒刷新一次
    }
    s_ota_ui_task_handle = NULL; // 标记任务结束
    vTaskDelete(NULL); // 删除自身任务
}

// 启动 OTA UI 刷新任务
static void ota_ui_task_start(void)
{
    if (s_ota_ui_task_handle) { // 已经存在则不重复创建
        return;
    }
    s_ota_ui_task_run = true; // 标记运行
    xTaskCreate(ota_ui_progress_task, "ota_ui_progress", 2048, NULL, 5, &s_ota_ui_task_handle); // 创建任务
}

// 停止 OTA UI 刷新任务
static void ota_ui_task_stop(void)
{
    if (!s_ota_ui_task_handle) { // 任务不存在直接返回
        return;
    }
    s_ota_ui_task_run = false; // 通知任务退出
    while (s_ota_ui_task_handle) { // 等待任务自行退出
        vTaskDelay(pdMS_TO_TICKS(50)); // 短暂等待
    }
}

// 执行 OTA：
// - 检查 U 盘与升级文件
// - 分段写入并刷新进度
// - 成功/失败更新魔术字
static esp_err_t ota_run_update(bool *did_update)
{
    // 进入 OTA 时播放提示音
    TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", RECOVERY_AUDIO, false); // 播放提示音
    vTaskDelay(pdMS_TO_TICKS(200)); // 等待音频起播
    // 初始化输出状态
    // 初始化输出标记
    if (did_update) { // 判断输出参数是否有效
        *did_update = false; // 默认未更新
    }

    // 如果已成功 OTA，直接跳过本次升级
    usb_ota_magic_init();
    // 如果上次已成功升级则跳过本次 OTA
    if (usb_ota_magic_get() == USB_OTA_MAGIC_SUCCESS) { // 判断是否已成功升级过
        ESP_LOGI(TAG, "Magic=0x%04x, skip OTA", usb_ota_magic_get()); // 打印跳过日志
        return ESP_OK; // 直接返回成功
    }

    // 启动 MSC Host（负责挂载 /usb）
    esp_err_t ret = usb_ota_host_start();
    // 启动 USB Host 失败则走错误流程
    if (ret != ESP_OK) { // 判断 host 启动结果
        ESP_LOGE(TAG, "Start MSC host failed: %s", esp_err_to_name(ret)); // 打印失败原因
        goto err; // 跳转到错误处理
    }

    // 注册进度事件（真实字节进度）：
    // - 事件只更新内部进度值
    // - UI 通过 usb_ota_get_progress() 拉取并显示
    usb_ota_progress_begin();

    // 检查是否已挂载 U 盘
    bool mounted = false;
    ret = usb_ota_is_usb_mounted(&mounted);
    // 挂载状态读取失败则走错误流程
    if (ret != ESP_OK) { // 判断挂载状态读取是否成功
        ESP_LOGE(TAG, "Check mount failed: %s", esp_err_to_name(ret)); // 打印失败原因
        goto err; // 跳转到错误处理
    }
    // 仅在已挂载时检查 OTA 文件是否存在
    if (mounted) { // 已挂载时检查文件
        bool has_file = false; // 记录文件是否存在
        // 检查 OTA 文件是否存在
        ret = usb_ota_has_ota_file(&has_file);
        // 文件检查失败则走错误流程
        if (ret != ESP_OK) { // 判断检查结果
            ESP_LOGE(TAG, "Check OTA file failed: %s", esp_err_to_name(ret)); // 打印失败原因
            goto err; // 跳转到错误处理
        }
        // 未找到 OTA 文件则走错误流程
        if (!has_file) { // 未找到 OTA 文件
            ESP_LOGW(TAG, "OTA file not found: %s", USB_OTA_BIN_PATH); // 打印警告
            ret = ESP_ERR_NOT_FOUND; // 返回未找到错误码
            goto err; // 跳转到错误处理
        }
    }
    // 进入 OTA 后给一个初始进度
    ota_ui_task_start(); // 启动 UI 刷新任务
    // 初始化 OTA 句柄（开始 OTA 流程）
    esp_msc_ota_handle_t handle = NULL; // OTA 句柄
    esp_msc_ota_config_t config = { // OTA 配置参数
        .ota_bin_path = USB_OTA_BIN_PATH, // OTA 文件路径
        .wait_msc_connect = mounted ? 0 : pdMS_TO_TICKS(10000), // 未挂载时等待连接
        .skip_msc_connect_wait = mounted, // 已挂载则跳过等待
    };
    ret = esp_msc_ota_begin(&config, &handle); // 开始 OTA 流程
    // OTA Begin 失败则走错误流程
    if (ret != ESP_OK) { // 判断 begin 是否成功
        ESP_LOGE(TAG, "esp_msc_ota_begin failed: %s", esp_err_to_name(ret)); // 打印失败原因
        goto err; // 跳转到错误处理
    }
    ESP_LOGI(TAG, "TFT_USB_Updata_Progress"); // 打印进入进度刷新的日志
    // 循环写入 OTA，并每次刷新进度
    do {
        ret = esp_msc_ota_perform(handle); // 执行一次写入
        vTaskDelay(pdMS_TO_TICKS(10)); // 等待 UI 刷新窗口
    } while (ret == ESP_OK && !esp_msc_ota_is_complete_data_received(handle));

    // 完成写入后收尾
    // 正常返回后进入收尾流程
    if (ret == ESP_OK) { // 判断写入是否成功
        // 仅在成功状态时允许 end
        if (esp_msc_ota_get_status(handle) != ESP_MSC_OTA_SUCCESS) { // 校验内部状态
            ret = ESP_ERR_INVALID_STATE; // 标记状态错误
            goto err; // 跳转到错误处理
        }
        ret = esp_msc_ota_end(handle); // 结束 OTA 流程
        // end 成功则标记完成并退出
        if (ret == ESP_OK) { // 判断 end 是否成功
            usb_ota_magic_set(USB_OTA_MAGIC_SUCCESS); // 设置成功魔术字
            // 回填成功标记
            if (did_update) { // 判断输出参数有效性
                *did_update = true; // 标记发生过更新
            }
            ota_ui_task_stop(); // 停止 UI 刷新任务
            ota_progress_set(usb_ota_get_progress()); // 刷新进度显示
            usb_ota_progress_end(); // 注销进度事件
            return ESP_OK; // 返回成功
        }
    }

 err:
    // 失败清理与 UI 提示
    vTaskDelay(pdMS_TO_TICKS(1000)); // 等待 UI 刷新窗口
    // 有有效 handle 才执行 abort
    if (handle) { // 判断句柄是否有效
        esp_msc_ota_abort(handle); // 终止 OTA 流程
    }
    ota_ui_task_stop(); // 停止 UI 刷新任务
    usb_ota_progress_end(); // 注销进度事件
    // 写入失败魔术字：本次上电避免重复失败
    usb_ota_magic_set(USB_OTA_MAGIC_SUCCESS); // 设置失败魔术字
    usb_ota_reset_progress(); // 清空进度
    ota_progress_set(usb_ota_get_progress()); // 刷新失败进度显示
    vTaskDelay(pdMS_TO_TICKS(1000)); // 等待 UI 显示
    return ESP_FAIL; // 返回失败

}

// OTA 页面主流程：
// - 切到进度页并初始化显示
// - 执行 OTA（阻塞到完成或失败）
// - 成功重启；失败则等待按键/超时返回 Home
uint8_t ConsoleAPP_OTA_Demo(void)
{
    uint8_t Output = DEMO_NA; // 默认输出状态
    bool did_update = false; // 是否发生更新
    esp_err_t ret; // 保存 OTA 返回值

    // 切到 OTA 进度页并初始化显示
    ESP_LOGI(TAG, "SCREEN_ID_USB_UPDATA_PROGRESS_SCREEN"); // 打印切屏日志
    TFT_Display_Change_Page(USB_Updata_Progress_Screen); // 切到 OTA 进度页
    ota_progress_set(1); // 设置初始进度
    // 执行 OTA（此处阻塞直到完成或失败）
    ret = ota_run_update(&did_update); // 执行 OTA 流程

    // 成功则重启
    // 成功且确实更新过则重启
    if (ret == ESP_OK && did_update) // OTA 成功且实际更新
    {
        ESP_LOGI(TAG, "USB_UPDATA_PROGRESS_SCREEN Success"); // 打印成功日志
        ota_progress_set(100); // 显示 100%
        vTaskDelay(pdMS_TO_TICKS(500)); // 等待 UI 刷新
        esp_restart(); // 重启系统
    }

    // 失败或未更新：停留在页面等待返回
    ESP_LOGW(TAG, "OTA failed or no update, ret=%s did=%d", esp_err_to_name(ret), did_update); // 打印失败/未更新日志

    // 任意键或 5 分钟超时返回 Home
    const TickType_t wait_start = xTaskGetTickCount(); // 记录等待起点
    const TickType_t wait_timeout = pdMS_TO_TICKS(1 * 10 * 1000); // 设置等待超时
    while (Output == DEMO_NA)
    {
        uint8_t key_code = Keypad_Code_Get();
        // 任意按键返回 Home
        if (key_code != KF_NA) // 检测是否有按键
        {
            Output = DEMO_HOME; // 按键返回 Home
        }
        // 超时自动返回 Home
        if ((xTaskGetTickCount() - wait_start) >= wait_timeout) // 判断是否超时
        {
            Output = DEMO_HOME; // 超时返回 Home
        }
        vTaskDelay(pdMS_TO_TICKS(200)); // 循环延时
    }

    return Output; // 返回下一状态
}
