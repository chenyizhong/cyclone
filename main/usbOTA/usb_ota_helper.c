/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP USB U盘升级
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：USB U盘 OTA 辅助逻辑
—————————————————————————————————————————————————————————————————————————————————*/

#include "usb_ota_helper.h"

#include <sys/stat.h>
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_msc_host.h"
#include "esp_msc_ota.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"

/* 持久在软重启之间的魔术字；断电后会清零
 * - 值为 USB_OTA_MAGIC_SUCCESS 表示上次 OTA 成功，UI 可跳过再次刷写
 * - 非成功值（含随机值）在 usb_ota_magic_init() 里归零
 */
static RTC_NOINIT_ATTR uint16_t s_usb_ota_magic;
static const char *TAG = "usb_ota_helper";

static bool s_ota_event_handler_registered = false;
static int s_stage_progress = 0;
static volatile uint8_t s_last_progress = 0;
static bool s_ota_in_progress = false;


static esp_msc_host_handle_t s_host = NULL;
static bool s_event_handler_registered = false;

// MSC Host 事件回调：打印挂载/断开过程
static void msc_host_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    switch (event_id) { // 根据 MSC Host 事件类型处理
    case ESP_MSC_HOST_INSTALL:
        ESP_LOGI(TAG, "MSC host installed"); // 提示 host 已安装
        break;
    case ESP_MSC_HOST_CONNECT:
        ESP_LOGI(TAG, "USB device connected, mounting..."); // 提示设备已连接
        break;
    case ESP_MSC_HOST_VFS_REGISTER:
        ESP_LOGI(TAG, "USB mass storage mounted at /usb"); // 提示挂载完成
        break;
    case ESP_MSC_HOST_VFS_UNREGISTER:
        ESP_LOGW(TAG, "USB mass storage unmounted"); // 提示卸载完成
        break;
    case ESP_MSC_HOST_DISCONNECT:
        ESP_LOGW(TAG, "USB device disconnected"); // 提示设备断开
        break;
    case ESP_MSC_HOST_UNINSTALL:
        ESP_LOGI(TAG, "MSC host uninstalled"); // 提示 host 已卸载
        break;
    default:
        break; // 未关心的事件忽略
    }
}

// 将进度限制在 0~100
static uint8_t clamp_u8_progress(int progress)
{
    if (progress < 0) { // 小于 0 则归 0
        return 0; // 返回最小值
    }
    if (progress > 100) { // 大于 100 则归 100
        return 100; // 返回最大值
    }
    return (uint8_t)progress; // 返回 0~100 之间的进度
}

// 进度事件回调：只更新内部进度，不做 UI 操作（避免耦合）
// event_data:
// - ESP_MSC_OTA_WRITE_FLASH: float progress (0.0 ~ 1.0)
static void msc_ota_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg; // 未使用参数
    if (event_base != ESP_MSC_OTA_EVENT) { // 过滤非 OTA 事件
        return; // 直接返回
    }
    switch (event_id) { // 根据 OTA 事件类型更新进度
    case ESP_MSC_OTA_START:
        s_stage_progress = 1; // 起始阶段进度
        s_last_progress = 1; // 对外进度为 1%
        s_ota_in_progress = true; // 标记 OTA 进行中
        break;
    case ESP_MSC_OTA_READY_UPDATE:
        s_stage_progress = 2; // 准备阶段进度
        s_last_progress = 2; // 对外进度为 2%
        s_ota_in_progress = true; // 标记 OTA 进行中
        break;
    case ESP_MSC_OTA_WRITE_FLASH: {
        float prog = event_data ? *(float *)event_data : 0.0f; // 读取组件上报的 0.0~1.0 进度
        if (prog < 0.0f) prog = 0.0f; // 下限保护
        if (prog > 1.0f) prog = 1.0f; // 上限保护
        s_last_progress = clamp_u8_progress((int)(prog * 100.0f + 0.5f)); // 转换成百分比
        if (s_last_progress < 3) s_last_progress = 3; // 写入阶段最低进度
        if (s_last_progress > 98) s_last_progress = 99; // 写入阶段最高进度
        s_stage_progress = s_last_progress; // 同步阶段进度
        s_ota_in_progress = true; // 标记 OTA 进行中
        break;
    }
    case ESP_MSC_OTA_UPDATE_BOOT_PARTITION:
        s_stage_progress = 3; // 切换引导分区阶段
        s_last_progress = 3; // 对外显示为 3%
        s_ota_in_progress = true; // 标记 OTA 进行中
        break;
    case ESP_MSC_OTA_FINISH:
        s_stage_progress = 100; // 完成阶段
        s_last_progress = 100; // 对外显示 100%
        s_ota_in_progress = false; // 标记 OTA 结束
        break;
    case ESP_MSC_OTA_ABORT:
    case ESP_MSC_OTA_FAILED:
        s_stage_progress = 0; // 异常则清零
        s_last_progress = 0; // 对外显示失败
        s_ota_in_progress = false; // 标记 OTA 结束
        break;
    default:
        break; // 未关心的事件忽略
    }
}


// 获取当前 OTA 进度（0~100）
uint8_t usb_ota_get_progress(void)
{
    return s_last_progress; // 返回当前进度百分比
}

// 重置 OTA 进度与状态
void usb_ota_reset_progress(void)
{
    s_stage_progress = 0; // 清空阶段进度
    s_last_progress = 0; // 清空对外进度
    s_ota_in_progress = false; // 清除进行中标志
}

// 注册 OTA 进度事件（从组件获取真实进度）
void usb_ota_progress_begin(void)
{
    // 注册 ESP_MSC_OTA_EVENT，用于获取真实字节进度
    if (s_ota_event_handler_registered) { // 已注册则直接返回
        return; // 避免重复注册
    }
    (void)esp_event_loop_create_default(); // 确保事件循环存在
    esp_event_handler_register(ESP_MSC_OTA_EVENT, ESP_EVENT_ANY_ID, &msc_ota_event_handler, NULL); // 注册 OTA 事件处理
    s_ota_event_handler_registered = true; // 标记已注册
}

// 注销 OTA 进度事件
void usb_ota_progress_end(void)
{
    // 注销事件，避免重复注册导致的覆盖警告
    if (!s_ota_event_handler_registered) { // 未注册则直接返回
        return; // 避免重复注销
    }
    esp_event_handler_unregister(ESP_MSC_OTA_EVENT, ESP_EVENT_ANY_ID, &msc_ota_event_handler); // 注销 OTA 事件
    s_ota_event_handler_registered = false; // 清除注册标志
}

/* 初始化魔术字，UI 层应在系统启动后调用一次 */
// 初始化 OTA 魔术字（非成功/失败即清零）
void usb_ota_magic_init(void)
{
    /* 如果是掉电上电，RTC_NOINIT 内容会变成随机值，这里将非成功值统一视为 0 */
    if (s_usb_ota_magic != USB_OTA_MAGIC_SUCCESS && // 非成功值
        s_usb_ota_magic != USB_OTA_MAGIC_FAIL) { // 非失败值
        s_usb_ota_magic = 0; // 统一清零
    }
}

// 获取 OTA 魔术字
uint16_t usb_ota_magic_get(void)
{
    return s_usb_ota_magic; // 返回当前魔术字
}

// 设置 OTA 魔术字
void usb_ota_magic_set(uint16_t magic)
{
    s_usb_ota_magic = magic; // 设置魔术字
}

// 清除 OTA 魔术字
void usb_ota_magic_clear(void)
{
    s_usb_ota_magic = 0; // 清空魔术字
}

/* 启动 MSC Host：创建 USB Host + FAT 挂载到 /usb，重复调用无害 */
// 启动 USB MSC Host（挂载 /usb）
esp_err_t usb_ota_host_start(void)
{
    if (s_host) { // 已经安装过 host
        return ESP_OK; // 直接返回成功
    }

    /* 确保事件循环存在；如果已创建会返回 ESP_ERR_INVALID_STATE，可忽略 */
    (void)esp_event_loop_create_default(); // 创建默认事件循环

    if (!s_event_handler_registered) { // 未注册事件回调
        /* 打印 MSC Host 的连接/卸载过程，方便排查是否已经挂载 U 盘 */
        esp_event_handler_register(ESP_MSC_HOST_EVENT, ESP_EVENT_ANY_ID, &msc_host_event_handler, NULL); // 注册 Host 事件
        s_event_handler_registered = true; // 标记已注册
    }

    const esp_msc_host_config_t msc_host_config = { // MSC Host 参数配置
        .base_path = "/usb", // 挂载路径
        .host_driver_config = DEFAULT_MSC_HOST_DRIVER_CONFIG(), // Host 驱动默认配置
        .vfs_fat_mount_config = DEFAULT_ESP_VFS_FAT_MOUNT_CONFIG(), // FATFS 挂载默认配置
        .host_config = DEFAULT_USB_HOST_CONFIG(), // USB Host 默认配置
    };
    return esp_msc_host_install(&msc_host_config, &s_host); // 安装 MSC Host 并返回结果
}

/* 停止 MSC Host，可选调用 */
// 停止 USB MSC Host
void usb_ota_host_stop(void)
{
    if (s_host) { // 判断 host 是否已安装
        esp_msc_host_uninstall(s_host); // 卸载 MSC Host
        s_host = NULL; // 清空 host 句柄
    }
}

/* 是否已挂载 /usb（通过 stat 判断） */
// 检查 /usb 是否挂载
esp_err_t usb_ota_is_usb_mounted(bool *mounted)
{
    ESP_RETURN_ON_FALSE(mounted, ESP_ERR_INVALID_ARG, TAG, "mounted is NULL"); // 参数校验

    struct stat st; // 用于检测 /usb 挂载状态
    /* /usb 挂载后 stat 会成功；未挂载时返回 ENOENT */
    if (stat("/usb", &st) == 0) { // stat 成功表示已挂载
        *mounted = true; // 设置已挂载
    } else { // stat 失败表示未挂载
        *mounted = false; // 设置未挂载
    }
    return ESP_OK; // 返回执行结果
}

/* 是否存在 OTA bin 文件 */
// 检查 OTA 文件是否存在
esp_err_t usb_ota_has_ota_file(bool *present)
{
    ESP_RETURN_ON_FALSE(present, ESP_ERR_INVALID_ARG, TAG, "present is NULL"); // 参数校验
    struct stat st; // 文件状态结构体
    if (stat(USB_OTA_BIN_PATH, &st) == 0) { // 判断文件是否存在
        *present = true; // 存在则置 true
    } else { // stat 失败
        *present = false; // 不存在则置 false
    }
    return ESP_OK; // 返回执行结果
}

/* 魔术字为 0 且存在 OTA 文件时执行 OTA；可选刷完重启 */
// 一键 OTA：内部完成挂载、检测与更新
esp_err_t usb_ota_try_update(bool auto_reboot, bool *did_update)
{
    if (did_update) { // 判断输出参数是否存在
        *did_update = false; // 默认未更新
    }

    usb_ota_magic_init(); // 初始化魔术字
    if (s_usb_ota_magic == USB_OTA_MAGIC_SUCCESS) { // 如果上次已成功
        ESP_LOGI(TAG, "Magic=0x%04x, skip OTA", s_usb_ota_magic); // 打印跳过日志
        return ESP_OK; // 直接返回成功
    }

    ESP_RETURN_ON_ERROR(usb_ota_host_start(), TAG, "Start MSC host failed"); // 启动 MSC host
    if (s_ota_event_handler_registered) { // 判断是否已注册事件
        esp_event_handler_register(ESP_MSC_OTA_EVENT, ESP_EVENT_ANY_ID, &msc_ota_event_handler, NULL); // 注册 OTA 事件
        s_ota_event_handler_registered = true; // 标记已注册
    }

    bool mounted = false; // /usb 挂载状态
    ESP_RETURN_ON_ERROR(usb_ota_is_usb_mounted(&mounted), TAG, "Check mount failed"); // 检查挂载

    if (mounted) { // 已挂载时检查文件
        bool has_file = false; // OTA 文件是否存在
        ESP_RETURN_ON_ERROR(usb_ota_has_ota_file(&has_file), TAG, "Check OTA file failed"); // 检查 OTA 文件
        if (!has_file) { // 未找到 OTA 文件
            ESP_LOGW(TAG, "OTA file not found: %s", USB_OTA_BIN_PATH); // 打印警告
            return ESP_ERR_NOT_FOUND; // 返回未找到错误
        }
    }

    /* 直接使用简单模式 esp_msc_ota：内部等待 U 盘连接、挂载 /usb，完成读文件、校验、写 OTA 分区
     * 若已经挂载过，则跳过等待，避免事件已上报导致的超时 */
    const esp_msc_ota_config_t config = { // OTA 配置参数
        .ota_bin_path = USB_OTA_BIN_PATH, // OTA 文件路径
        .wait_msc_connect = mounted ? 0 : pdMS_TO_TICKS(10000), // 未挂载时等待 U 盘连接
        .skip_msc_connect_wait = mounted, // 已挂载则跳过等待
    };

    esp_err_t ret = esp_msc_ota(&config); // 启动 MSC OTA（阻塞直到完成/失败）
    if (ret == ESP_OK) { // OTA 成功
        s_usb_ota_magic = USB_OTA_MAGIC_SUCCESS; // 设置成功魔术字
        if (did_update) { // 输出参数有效
            *did_update = true; // 标记发生过更新
        }
        ESP_LOGI(TAG, "MSC OTA finished"); // 打印完成日志
        if (auto_reboot) { // 判断是否自动重启
            esp_restart(); // 重启系统
        }
    } else { // OTA 失败
        ESP_LOGE(TAG, "MSC OTA failed: %s", esp_err_to_name(ret)); // 打印失败日志
    }

    return ret; // 返回 OTA 结果
}
