#pragma once

#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

/* USB MSC OTA 辅助接口（UI 层调用）
 *
+ 设计思路：
 * - 封装 MSC Host 挂载、OTA 调用和“魔术字”状态，UI 只需检查并触发。
 * - 魔术字放 RTC_NOINIT：上电后为 0，软重启可保持；刷完写 0xAA55 代表成功。
 *
 * 推荐调用顺序（例：在 Home 界面 on_enter）：
 *   usb_ota_magic_init();                // 上电后第一次调用，非成功值都归零
 *   usb_ota_host_start();                // 确保 MSC Host 已启动，重复调用安全
 *   usb_ota_is_usb_mounted(&mounted);    // 是否已挂载到 /usb
 *   usb_ota_has_ota_file(&has_file);     // 是否存在 OTA bin
 *   usb_ota_try_update(true, &did);      // 魔术字为 0 且有文件时执行 OTA，可选自动重启
 *
 * 注意：
 * - P4 的 USB HS/FS DP/DM 按板子原理图接（HS: pin 49/50 或 FS: 24/25/26/27），
 *   这里不再引用 S3 的 19/20。
 * - OTA 文件默认 "/usb/update.bin"（挂载点 /usb），可在 menuconfig 设置 CONFIG_USB_OTA_BIN_PATH。
 */

#define USB_OTA_MAGIC_SUCCESS 0xAA55
// OTA 失败标记：用于本次上电内避免反复失败
#define USB_OTA_MAGIC_FAIL 0x55FF
/* OTA bin 默认路径，可用 menuconfig 的 CONFIG_USB_OTA_BIN_PATH 覆盖 */
#ifdef CONFIG_USB_OTA_BIN_PATH
#define USB_OTA_BIN_PATH CONFIG_USB_OTA_BIN_PATH
#else
#define USB_OTA_BIN_PATH "/usb/update.bin"
#endif
/* 初始化魔术字（仅需调用一次） */
void usb_ota_magic_init(void);
uint16_t usb_ota_magic_get(void);
void usb_ota_magic_set(uint16_t magic);
void usb_ota_magic_clear(void);

/* 启动/关闭 MSC Host（重复调用安全） */
esp_err_t usb_ota_host_start(void);
void usb_ota_host_stop(void);

/* 检查 U 盘是否挂载到 /usb */
esp_err_t usb_ota_is_usb_mounted(bool *mounted);

/* 检查 OTA 文件是否存在 */
esp_err_t usb_ota_has_ota_file(bool *present);

uint8_t usb_ota_get_progress(void);
void usb_ota_reset_progress(void);
// 进度事件监听：
// - 仅注册/注销 ESP_MSC_OTA_EVENT（内部更新进度值，不直接操作 UI）
// - UI 层用 usb_ota_get_progress() 读取真实进度
void usb_ota_progress_begin(void);
void usb_ota_progress_end(void);

/* 如魔术字为 0 且存在 OTA 文件，则执行 OTA。
 * did_update: 可选，输出本次是否真的刷写了固件。
 * auto_reboot: true 时刷完直接 esp_restart()，false 时只返回结果。
 */
esp_err_t usb_ota_try_update(bool auto_reboot, bool *did_update);
