/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP SD卡挂载
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：SD 卡挂载与文件访问
—————————————————————————————————————————————————————————————————————————————————*/


#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"


#include <dirent.h> // 操作文件目录
#if SOC_SDMMC_IO_POWER_EXTERNAL
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#endif

#include "sdcardDrv.h"

#define EXAMPLE_MAX_CHAR_SIZE    64

#define EXAMPLE_IS_UHS1    (CONFIG_EXAMPLE_SDMMC_SPEED_UHS_I_SDR50 || CONFIG_EXAMPLE_SDMMC_SPEED_UHS_I_DDR50)

#ifdef CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS
const char* names[] = {"CLK", "CMD", "D0", "D1", "D2", "D3"};
const int pins[] = {CONFIG_EXAMPLE_PIN_CLK,
                    CONFIG_EXAMPLE_PIN_CMD,
                    CONFIG_EXAMPLE_PIN_D0
                    #ifdef CONFIG_EXAMPLE_SDMMC_BUS_WIDTH_4
                    ,CONFIG_EXAMPLE_PIN_D1,
                    CONFIG_EXAMPLE_PIN_D2,
                    CONFIG_EXAMPLE_PIN_D3
                    #endif
                    };

const int pin_count = sizeof(pins)/sizeof(pins[0]);


pin_configuration_t config = {
    .names = names,
    .pins = pins,
#if CONFIG_EXAMPLE_ENABLE_ADC_FEATURE
    .adc_channels = adc_channels,
#endif
};


#endif //CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS
sdmmc_card_t *card;
bool g_sdcard_mounted = false;
sdmmc_host_t host = SDMMC_HOST_DEFAULT();


// 写文件示例：向指定路径写入字符串
esp_err_t s_example_write_file(const char *path, char *data)
{
    ESP_LOGI("sdmmc", "Opening file %s", path); // 打印即将写入的文件路径
    FILE *f = fopen(path, "w"); // 以写入方式打开文件
    if (f == NULL) { // 判断文件是否打开成功
        ESP_LOGE("sdmmc", "Failed to open file for writing"); // 打印打开失败信息
        return ESP_FAIL; // 失败则返回错误
    }
    fprintf(f, data); // 将数据写入文件
    fclose(f); // 关闭文件句柄
    ESP_LOGI("sdmmc", "File written"); // 打印写入完成日志

    return ESP_OK; // 返回成功
}

// 读文件示例：读取一行并打印
esp_err_t s_example_read_file(const char *path)
{
    ESP_LOGI("sdmmc", "Reading file %s", path); // 打印即将读取的文件路径
    FILE *f = fopen(path, "r"); // 以只读方式打开文件
    if (f == NULL) { // 判断文件是否打开成功
        ESP_LOGE("sdmmc", "Failed to open file for reading"); // 打印打开失败信息
        return ESP_FAIL; // 失败则返回错误
    }
    char line[EXAMPLE_MAX_CHAR_SIZE]; // 读取缓冲区
    fgets(line, sizeof(line), f); // 读取一行内容
    fclose(f); // 关闭文件句柄

    // strip newline // 去掉末尾换行符
    char *pos = strchr(line, '\n'); // 查找换行符位置
    if (pos) { // 如果找到了换行符
        *pos = '\0'; // 用字符串结束符替换
    }
    ESP_LOGI("sdmmc", "Read from file: '%s'", line); // 打印读取的内容

    return ESP_OK; // 返回成功
}


// 判断是否是常见音视频文件
// 判断是否为常见音视频文件
static bool is_media_file(const char *name)
{
    const char *ext = strrchr(name, '.');  // 找到最后一个 .
    if (!ext) return false; // 没有扩展名则不是媒体文件

    ext++; // 跳过 '.'

    // 常用音频格式
    if (!strcasecmp(ext, "mp3")) return true; // mp3
    if (!strcasecmp(ext, "wav")) return true; // wav
    if (!strcasecmp(ext, "aac")) return true; // aac
    if (!strcasecmp(ext, "flac")) return true; // flac

    // 常用视频格式
    if (!strcasecmp(ext, "mp4")) return true; // mp4
    if (!strcasecmp(ext, "avi")) return true; // avi
    if (!strcasecmp(ext, "wmv")) return true; // wmv
    if (!strcasecmp(ext, "mov")) return true; // mov
    if (!strcasecmp(ext, "mjpeg")) return true; // mjpeg

    return false; // 非常用音视频扩展名
}
// 只输出音频/视频文件
// 遍历目录并打印音视频文件
void list_media_files(const char *path)
{
    DIR *dir = opendir(path); // 打开目录句柄
    if (!dir) { // 判断目录是否打开成功
        ESP_LOGE("media", "Cannot open directory: %s", path); // 打印错误日志
        return; // 直接返回
    }

    struct dirent *entry; // 目录项指针
    struct stat st; // 文件属性结构体
    char full_path[512]; // 组合完整路径的缓冲区

    ESP_LOGI("media", "=== Scanning folder: %s ===", path); // 打印扫描路径

    while ((entry = readdir(dir)) != NULL) { // 逐项读取目录

        vTaskDelay(1);  // 防止 WDT

        // 跳过 "." 和 ".."
        if (strcmp(entry->d_name, ".") == 0 || // 当前目录
            strcmp(entry->d_name, "..") == 0) // 上级目录
            continue; // 直接跳过

        // 组合完整路径
        snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name); // 拼接路径

        // 获取 stat（确认是文件还是文件夹）
        if (stat(full_path, &st) != 0) continue; // 获取失败则跳过

        // 文件夹 → 不输出（不递归）
        if (S_ISDIR(st.st_mode)) { // 如果是目录
            ESP_LOGI("media", "[DIR ] %s", full_path); // 打印目录信息
            continue; // 不递归子目录
        }

        // 如果是音频/视频文件 → 打印
        if (is_media_file(entry->d_name)) { // 判断是否为音视频文件
            ESP_LOGW("media", "[MEDIA] %s (%ld bytes)", full_path, st.st_size); // 打印文件信息
        }
    }
    ESP_LOGW("media", "file search end"); // 扫描结束日志
    closedir(dir); // 关闭目录句柄
}


// SD 卡初始化与挂载
void sdcard_init(void)
{
    esp_err_t ret; // 保存函数返回值
    card = NULL; // 初始化卡指针
    g_sdcard_mounted = false; // 初始化挂载标志
  
    esp_vfs_fat_sdmmc_mount_config_t mount_config = { // FATFS 挂载配置
#ifdef CONFIG_EXAMPLE_FORMAT_IF_MOUNT_FAILED
        .format_if_mount_failed = true, // 挂载失败自动格式化
#else
        .format_if_mount_failed = false, // 挂载失败不格式化
#endif // EXAMPLE_FORMAT_IF_MOUNT_FAILED
        .max_files = 5, // 最大打开文件数
        .allocation_unit_size = 16 * 1024 // 分配单元大小
    };
    
    const char mount_point[] = MOUNT_POINT; // 挂载点路径
    ESP_LOGI("sdmmc", "Initializing SD card Using SDMMC peripheral"); // 打印初始化日志
    
#if CONFIG_EXAMPLE_SDMMC_SPEED_HS
    host.max_freq_khz = SDMMC_FREQ_HIGHSPEED; // 高速模式频率
#elif CONFIG_EXAMPLE_SDMMC_SPEED_UHS_I_SDR50
    host.slot = SDMMC_HOST_SLOT_0; // 选择 slot0
    host.max_freq_khz = SDMMC_FREQ_SDR50; // SDR50 频率
    host.flags &= ~SDMMC_HOST_FLAG_DDR;
#elif CONFIG_EXAMPLE_SDMMC_SPEED_UHS_I_DDR50
    host.slot = SDMMC_HOST_SLOT_0; // 选择 slot0
    host.max_freq_khz = SDMMC_FREQ_DDR50; // DDR50 频率
#endif

    sd_pwr_ctrl_ldo_config_t ldo_config = { // 片上 LDO 配置
        .ldo_chan_id = CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_IO_ID, // 选择 LDO 通道
    };
    sd_pwr_ctrl_handle_t pwr_ctrl_handle = NULL; // LDO 电源控制句柄
    ret = sd_pwr_ctrl_new_on_chip_ldo(&ldo_config, &pwr_ctrl_handle); // 创建 LDO 控制器
    if (ret != ESP_OK) { // 判断创建是否成功
        ESP_LOGE("sdmmc", "Failed to create a new on-chip LDO power control driver"); // 打印错误日志
        return; // 创建失败直接返回
    }
    host.pwr_ctrl_handle = pwr_ctrl_handle; // 绑定电源控制句柄


    sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT(); // 使用默认 slot 配置
#if EXAMPLE_IS_UHS1
    slot_config.flags |= SDMMC_SLOT_FLAG_UHS1; // 使能 UHS1
#endif
    slot_config.width = 4; // 4 线模式
    slot_config.d0 = 7; // D1 引脚
    slot_config.d1 = 6; // D1 引脚
    slot_config.d2 = 34; // D2 引脚
    slot_config.d3 = 48; // D3 引脚
    slot_config.clk = 26; // 4 线模式
    slot_config.cmd = 27; // 4 线模式
    slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP; // 使能内部上拉

    ESP_LOGI("sdmmc", "Mounting filesystem"); // 打印挂载日志
    ret = esp_vfs_fat_sdmmc_mount(mount_point, &host, &slot_config, &mount_config, &card); // 挂载 FATFS

    if (ret != ESP_OK) { // 判断挂载是否成功
        if (ret == ESP_FAIL) { // 挂载失败
            ESP_LOGE("sdmmc", "Failed to mount filesystem. "
                     "If you want the card to be formatted, set the EXAMPLE_FORMAT_IF_MOUNT_FAILED menuconfig option."); // 提示格式化选项
        } else { // 其他初始化失败
            ESP_LOGE("sdmmc", "Failed to initialize the card (%s). "
                     "Make sure SD card lines have pull-up resistors in place.", esp_err_to_name(ret)); // 输出错误原因
#ifdef CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS
            check_sd_card_pins(&config, pin_count); // 检查 SD 引脚连接
#endif
        }
        return; // 挂载失败直接返回
    }
    g_sdcard_mounted = true; // 标记挂载成功
    ESP_LOGI("sdmmc", "Filesystem mounted"); // 打印挂载成功日志
    sdmmc_card_print_info(stdout, card); // 打印卡信息

// Format FATFS --- 格式化sd卡
#ifdef CONFIG_EXAMPLE_FORMAT_SD_CARD
    ret = esp_vfs_fat_sdcard_format(mount_point, card); // 格式化 SD 卡
    if (ret != ESP_OK) { // 判断格式化是否成功
        ESP_LOGE("sdmmc", "Failed to format FATFS (%s)", esp_err_to_name(ret)); // 打印格式化失败
        return; // 失败则返回
    }

    if (stat(file_foo, &st) == 0) { // 检查文件是否仍存在
        ESP_LOGI("sdmmc", "file still exists"); // 提示文件仍存在
        return; // 直接返回
    } else { // 文件不存在
        ESP_LOGI("sdmmc", "file doesn't exist, formatting done"); // 格式化完成
    }
#endif // CONFIG_EXAMPLE_FORMAT_SD_CARD
    
    // vTaskDelay(pdMS_TO_TICKS(4000));
    sdcard_readWriteTest(); // 一般第一次读空白sd卡格式化后，或者发现有多个分区时测试一下
    ESP_LOGI("sdmmc", "search video audio files...");
    list_media_files(MOUNT_POINT);// 遍历音频文件

}

// SD 卡是否挂载成功
bool sdcard_is_mounted(void)
{
    return g_sdcard_mounted && (card != NULL); // 只有已挂载且卡指针有效才返回 true
}


// example_write and read
// SD 卡读写测试（示例）
bool sdcard_readWriteTest()
{
    esp_err_t ret; // 保存函数返回值
    // First create a file. 创建文件的例程---------------
    const char *file_hello = MOUNT_POINT "/hello.avi"; // 定义临时文件路径
    char data[EXAMPLE_MAX_CHAR_SIZE]; // 数据缓冲区
    snprintf(data, EXAMPLE_MAX_CHAR_SIZE, "%s %s!\n", "Hello", card->cid.name); // 拼接写入内容
    ret = s_example_write_file(file_hello, data); // 写入测试文件
    if (ret != ESP_OK) { // 判断写入是否成功
        return false; // 失败返回 false
    }
    // First create a file. 创建文件的例程END---------------
    const char *file_foo = MOUNT_POINT "/foo.avi"; // 目标文件路径
    // Check if destination file exists before renaming --- 更改文件名(包括后缀)
    struct stat st; // 文件状态结构体
    if (stat(file_foo, &st) == 0) { // 检查目标文件是否存在
        // Delete it if it exists
        unlink(file_foo); // 删除已存在的目标文件
    }
    // Rename original file
    ESP_LOGI("sdmmc", "Renaming file %s to %s", file_hello, file_foo); // 打印重命名信息
    if (rename(file_hello, file_foo) != 0) { // 执行重命名
        ESP_LOGE("sdmmc", "Rename failed"); // 打印失败日志
        return false; // 返回失败
    }
    ret = s_example_read_file(file_foo); // 读取刚才重命名的文件
    if (ret != ESP_OK) { // 判断读取是否成功
        return false; // 失败返回 false
    }
    // Check if destination file exists before renaming --- 更改文件名(包括后缀) END
    const char *file_nihao = MOUNT_POINT "/nihao.mp4"; // 第二个测试文件路径
    memset(data, 0, EXAMPLE_MAX_CHAR_SIZE); // 清空缓冲区
    snprintf(data, EXAMPLE_MAX_CHAR_SIZE, "%s %s!\n", "Nihao", card->cid.name); // 拼接写入内容
    ret = s_example_write_file(file_nihao, data); // 写入第二个测试文件
    if (ret != ESP_OK) { // 判断写入是否成功
        return false; // 失败返回 false
    }
    //Open file for reading
    ret = s_example_read_file(file_nihao); // 读取第二个测试文件
    if (ret != ESP_OK) { // 判断读取是否成功
        return false; // 失败返回 false
    }
    return true; // 所有测试通过
}


// 增加lvgl所需的文件系统操作
// 实现3个必要回调
void *fs_open(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode) 
{
    // 转换: "S:/image/111222.bin" -> "/sdcard/image/111222.bin"
    char real_path[256];
    snprintf(real_path, sizeof(real_path), "/sdcard/%s", path + 1);
    return fopen(real_path, "rb");
}

lv_fs_res_t fs_close(lv_fs_drv_t *drv, void *file_p)
{
    fclose(file_p);
    return LV_FS_RES_OK;
}


lv_fs_res_t fs_read(lv_fs_drv_t *drv, void *file_p, void *buf, uint32_t btr, uint32_t *br)
{
    FILE *fp = (FILE *)file_p;
    
    if (fp == NULL || buf == NULL) {
        *br = 0;
        return LV_FS_RES_INV_PARAM;
    }
    
    // 清空错误标志
    clearerr(fp);
    
    // 读取数据
    size_t bytes_read = fread(buf, 1, btr, fp);
    *br = (uint32_t)bytes_read;
    
    // 检查读取结果
    if (bytes_read > 0) {
        // 成功读取了部分或全部数据
        return LV_FS_RES_OK;
    }
    else if (feof(fp)) {
        // 到达文件末尾（这是正常的）
        return LV_FS_RES_OK;
    }
    else if (ferror(fp)) {
        // 发生读取错误
        LV_LOG_ERROR("fread error: %s", strerror(errno));
        *br = 0;
        return LV_FS_RES_UNKNOWN;
    }
    
    // 其他未知情况
    *br = 0;
    return LV_FS_RES_UNKNOWN;
}


// 添加 seek 回调函数
lv_fs_res_t fs_seek(lv_fs_drv_t *drv, void *file_p, uint32_t pos, lv_fs_whence_t whence)
{
    FILE *fp = (FILE *)file_p;
    int c_whence;
    
    // 将 LVGL 的寻址模式转换为标准 C 库的模式
    switch (whence) {
        case LV_FS_SEEK_SET: c_whence = SEEK_SET; break;
        case LV_FS_SEEK_CUR: c_whence = SEEK_CUR; break;
        case LV_FS_SEEK_END: c_whence = SEEK_END; break;
        default: return LV_FS_RES_INV_PARAM;
    }
    
    if (fseek(fp, pos, c_whence) == 0) {
        return LV_FS_RES_OK;
    } else {
        return LV_FS_RES_UNKNOWN;
    }
}

// 添加 tell 回调函数
lv_fs_res_t fs_tell(lv_fs_drv_t *drv, void *file_p, uint32_t *pos_p)
{
    FILE *fp = (FILE *)file_p;
    long pos = ftell(fp);
    
    if (pos >= 0) {
        *pos_p = (uint32_t)pos;
        return LV_FS_RES_OK;
    } else {
        return LV_FS_RES_UNKNOWN;
    }
}

// 初始化函数（调用一次）
void lv_fs_driver_init(void) {
    static lv_fs_drv_t drv;
    lv_fs_drv_init(&drv);
    
    drv.letter = 'S';  // 驱动器字母
    drv.open_cb = fs_open;
    drv.close_cb = fs_close;
    drv.read_cb = fs_read;

    drv.seek_cb = fs_seek;
    drv.tell_cb = fs_tell;
    
    lv_fs_drv_register(&drv);
    ESP_LOGI("sdcardDrv", "lv_fs_driver_init done"); 


}


