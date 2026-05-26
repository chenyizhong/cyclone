#pragma once

#include <stdbool.h>
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#include "lvgl.h"
#include "ff.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MOUNT_POINT "/sdcard" // 自定义挂载点名字
// #define MOUNT_POINT "/storage/data" // 自定义挂载点名字
// SD 卡任务（在 main.c 里 xTaskCreate 调用它）
void sdcard_init(void);
esp_err_t s_example_read_file(const char *path);
// 只遍历媒体文件的接口
void list_media_files(const char *path);
bool sdcard_readWriteTest();
// SD 卡是否已成功挂载
bool sdcard_is_mounted(void);
//lvgl文件系统驱动初始化
void lv_fs_driver_init(void);

#ifdef __cplusplus
}
#endif

