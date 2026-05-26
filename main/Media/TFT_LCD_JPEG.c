// TFT_LCD_JPEG.c  (modified to support RGB565 for SPI, RGB565/RGB888 for MIPI)
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include "TFT_LCD_JPEG.h"
#include "TFT_LCD_LVGL.h"
#include "driver/jpeg_decode.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>


static const char *TAG = "TFT_LCD_JPEG";

// ---------- decoder handle ----------
static jpeg_decoder_handle_t jpgd_handle = NULL;

// ---------- playback task ----------
static TaskHandle_t mjpeg_play_task_handle = NULL;
static volatile bool stop_play_flag = false;
static volatile bool is_playing = false;
static uint32_t last_frame_time = 0;

// ---------- FPS UI ----------
static bool show_mjpeg_fps_en = false;
static lv_obj_t *fps_label = NULL;
static char fps_update_buf[32];
static bool Log_For_Size = false;
static void fps_label_update_cb(void *param)
{
    if (fps_label) {
        lv_label_set_text(fps_label, (const char *)param);
    }
}

typedef struct jpeg_item {
    char *filename;                     // key
    jpeg_res_handle_t *handle;          // value
    struct jpeg_item *next;
} jpeg_item_t;

// ---------- panel / fb context ----------
typedef struct {
    esp_lcd_panel_handle_t panel;
    bool is_spi;          // true: SPI path; false: DSI (framebuffer) path
    void *fb1;
    void *fb2;
    size_t fb_size;       // bytes of each framebuffer (if DSI)
    uint16_t panel_w;
    uint16_t panel_h;
    SemaphoreHandle_t buf_mutex;
    bool fb_current;      // toggle flag (false=fb1 active for writing)
} mjpeg_panel_ctx_t;

static mjpeg_panel_ctx_t panel_ctx = {0};

static jpeg_item_t *jpeg_list_head = NULL;

// ---------- global color format ----------
static bool g_jpeg_use_rgb888 = false; 

// ---------- helpers ----------
#define SOI1 0xFF
#define SOI2 0xD8
#define EOI1 0xFF
#define EOI2 0xD9

static bool find_next_jpeg(const uint8_t *buf, size_t len, size_t start, size_t *out_start, size_t *out_len)
{
    size_t i = start;
    while (i + 1 < len) {
        if (buf[i] == SOI1 && buf[i+1] == SOI2) break;
        i++;
    }
    if (i + 1 >= len) return false;
    size_t s = i;
    i = s + 2;
    while (i + 1 < len) {
        if (buf[i] == EOI1 && buf[i+1] == EOI2) {
            size_t e = i + 1;
            *out_start = s;
            *out_len = e - s + 1;
            return true;
        }
        i++;
    }
    return false;
}


// ---------- public: set panel handle & props ----------
esp_err_t TFT_LCD_JPEG_Set_Panel_Handle(esp_lcd_panel_handle_t panel, size_t fb_size, bool is_spi, uint16_t panel_w, uint16_t panel_h)
{
    if (!panel) return ESP_ERR_INVALID_ARG;
    panel_ctx.panel = panel;
    panel_ctx.fb_size = fb_size;
    panel_ctx.is_spi = is_spi;
    panel_ctx.panel_w = panel_w;
    panel_ctx.panel_h = panel_h;
    panel_ctx.fb1 = NULL; panel_ctx.fb2 = NULL;
    // panel_ctx.vsync_sem = NULL;
    panel_ctx.buf_mutex = NULL;
    panel_ctx.fb_current = false;
    return ESP_OK;
}

// ---------- init / del decoder ----------
esp_err_t TFT_LCD_JPEG_Initial(bool enable_rgb888)
{
    if (jpgd_handle) return ESP_OK;


    g_jpeg_use_rgb888 = enable_rgb888;   // MIPI 支援 RGB888

    ESP_LOGI("JPEG_INIT", "RGB888: %s",
             (g_jpeg_use_rgb888 ? "Enabled" : "Disabled"));

    jpeg_decode_engine_cfg_t eng_cfg = {
        .intr_priority = 1,
        .timeout_ms = 2000,
    };
    esp_err_t ret = jpeg_new_decoder_engine(&eng_cfg, &jpgd_handle);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "JPEG decoder engine created");
    } else {
        ESP_LOGE(TAG, "jpeg_new_decoder_engine fail: %s", esp_err_to_name(ret));
    }

    return ret;
}

esp_err_t TFT_LCD_JPEG_Del(void)
{
    if (!jpgd_handle) return ESP_OK;
    esp_err_t ret = jpeg_del_decoder_engine(jpgd_handle);
    if (ret == ESP_OK) {
        jpgd_handle = NULL;
        ESP_LOGI(TAG, "JPEG decoder engine deleted");
    } else {
        ESP_LOGE(TAG, "jpeg_del_decoder_engine fail: %s", esp_err_to_name(ret));
    }
    return ret;
}

// ---------- helper: decode to RGB565 or RGB888 ----------
static esp_err_t decode_to_rgb(
    const uint8_t *jpeg_data,
    size_t jpeg_len,
    void *out_buf,
    size_t out_bytes,
    uint32_t *out_w,
    uint32_t *out_h,
    bool use_rgb888   // true = RGB888 (3 bytes/pix), false = RGB565 (2 bytes/pix)
)
{
    if (!jpgd_handle) {
        ESP_LOGE(TAG, "jpgd_handle is NULL");
        return ESP_ERR_INVALID_STATE;
    }
    jpeg_decode_picture_info_t info;
    esp_err_t ret = jpeg_decoder_get_info(jpeg_data, jpeg_len, &info);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "jpeg_decoder_get_info fail: %s", esp_err_to_name(ret));
        return ret;
    }
    *out_w = info.width; *out_h = info.height;

    jpeg_decode_cfg_t cfg = {
        .output_format = use_rgb888 ? JPEG_DECODE_OUT_FORMAT_RGB888 : JPEG_DECODE_OUT_FORMAT_RGB565,
        // RGB565 使用 RGB，RGB888 使用 BGR（LVGL 驱动可能会转换）
        .rgb_order = use_rgb888 ? JPEG_DEC_RGB_ELEMENT_ORDER_BGR : JPEG_DEC_RGB_ELEMENT_ORDER_RGB,
        .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
    };
    uint32_t decoded_size = (uint32_t)out_bytes;
    ret = jpeg_decoder_process(jpgd_handle, &cfg, jpeg_data, jpeg_len, out_buf, out_bytes, &decoded_size);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "jpeg_decoder_process fail: %s", esp_err_to_name(ret));
        return ret;
    }
    return ESP_OK;
}

// ---------- helper: rgb888 -> rgb565 line conversion ----------
static void rgb888_to_rgb565_line(const uint8_t *src888, uint8_t *dst565, int pixels)
{
    // dst565 is little-endian 16-bit per pixel
    for (int i = 0; i < pixels; i++) {
        uint8_t r = src888[3*i + 0];
        uint8_t g = src888[3*i + 1];
        uint8_t b = src888[3*i + 2];
        uint16_t px = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        // little-endian store
        dst565[2*i + 0] = px & 0xFF;
        dst565[2*i + 1] = (px >> 8) & 0xFF;
    }
}

// ---------- Load image from FS (static JPEG show) ----------
static jpeg_item_t *jpeg_find(const char *filename)
{
    jpeg_item_t *p = jpeg_list_head;
    while (p) {
        if (strcmp(p->filename, filename) == 0)
            return p;
        p = p->next;
    }
    return NULL;
}

static void jpeg_insert(const char *filename, jpeg_res_handle_t *h)
{
    jpeg_item_t *node = calloc(1, sizeof(jpeg_item_t));
    node->filename = strdup(filename);
    node->handle = h;
    node->next = jpeg_list_head;
    jpeg_list_head = node;
}

static void jpeg_remove(const char *filename)
{
    jpeg_item_t *p = jpeg_list_head;
    jpeg_item_t *prev = NULL;

    while (p) {
        if (strcmp(p->filename, filename) == 0) {
            if (prev) prev->next = p->next;
            else jpeg_list_head = p->next;

            free(p->filename);
            free(p);
            return;
        }
        prev = p;
        p = p->next;
    }
}

esp_err_t TFT_LCD_JPEG_Load_Image_From_FS(const char *path, int32_t x, int32_t y)
{
    if (!path) return ESP_ERR_INVALID_ARG;

    struct stat st;
    if (stat(path, &st) != 0) return ESP_FAIL;
    size_t jpeg_len = st.st_size;

    FILE *f = fopen(path, "rb");
    if (!f) return ESP_FAIL;

    uint8_t *jpeg_buf = heap_caps_malloc(jpeg_len,
                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!jpeg_buf) { fclose(f); return ESP_ERR_NO_MEM; }

    fread(jpeg_buf, 1, jpeg_len, f);
    fclose(f);

    jpeg_decode_picture_info_t info;
    if (jpeg_decoder_get_info(jpeg_buf, jpeg_len, &info) != ESP_OK) {
        free(jpeg_buf);
        return ESP_FAIL;
    }

    bool use_rgb888_for_lvgl =
        (!panel_ctx.is_spi) ? g_jpeg_use_rgb888 : false;

    size_t out_bytes = info.width * info.height *
                       (use_rgb888_for_lvgl ? 3 : 2);

    jpeg_decode_memory_alloc_cfg_t mem_cfg = {
        .buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER
    };

    uint8_t *out_buf = jpeg_alloc_decoder_mem(out_bytes,
                                              &mem_cfg,
                                              &out_bytes);
    if (!out_buf) {
        free(jpeg_buf);
        return ESP_ERR_NO_MEM;
    }
    
    if (decode_to_rgb(jpeg_buf, jpeg_len, out_buf, out_bytes,
        (uint32_t *)&info.width, (uint32_t *)&info.height,
        use_rgb888_for_lvgl) != ESP_OK) {
        free(out_buf);
        free(jpeg_buf);
        return ESP_FAIL;
    }

    free(jpeg_buf);

    jpeg_res_handle_t *h = calloc(1, sizeof(jpeg_res_handle_t));
    if (!h) {
        free(out_buf);
        return ESP_ERR_NO_MEM;
    }

    lv_image_dsc_t *img = heap_caps_malloc(sizeof(lv_image_dsc_t),
                        MALLOC_CAP_SPIRAM);
    if (!img) {
        free(out_buf);
        free(h);
        return ESP_ERR_NO_MEM;
    }

    img->header.cf = use_rgb888_for_lvgl ?
                     LV_COLOR_FORMAT_RGB888 :
                     LV_COLOR_FORMAT_RGB565;
    img->header.w = info.width;
    img->header.h = info.height;
    img->data_size = out_bytes;
    img->data = out_buf;
    img->header.flags = LV_IMAGE_FLAGS_ALLOCATED;
    img->header.stride = use_rgb888_for_lvgl ?
                         (info.width * 3) : (info.width * 2);

    if (!TFT_LCD_LVGL_Lock(-1)) {
        free(out_buf);
        free(img);
        free(h);
        return ESP_ERR_TIMEOUT;
    }

    lv_obj_t *img_obj = lv_image_create(lv_screen_active());
    lv_image_set_src(img_obj, img);
    lv_obj_set_pos(img_obj, x, y);

    TFT_LCD_LVGL_Unlock();

    h->obj = img_obj;
    h->img_dsc = img;
    h->data = out_buf;

    // 若之前有載入過相同檔名，先刪除
    jpeg_item_t *old = jpeg_find(path);
    if (old) {
        TFT_LCD_JPEG_Unload_Image(path);
    }
    // 新增到列表
    jpeg_insert(path, h);
    return ESP_OK;
}

esp_err_t TFT_LCD_JPEG_Unload_Image(const char *path)
{
    jpeg_item_t *item = jpeg_find(path);
    if (!item) return ESP_OK;

    jpeg_res_handle_t *h = item->handle;

    if (TFT_LCD_LVGL_Lock(-1)) {
        if (h->obj) lv_obj_del(h->obj);
        TFT_LCD_LVGL_Unlock();
    }

    if (h->img_dsc) free(h->img_dsc);
    if (h->data) free(h->data);
    free(h);

    jpeg_remove(path);
    return ESP_OK;
}

// ---------- playback task ----------
typedef struct {
    char path[256];
    int play_times;
    int target_fps;
} play_args_t;

// 流式读取 JPEG 帧的辅助函数
static bool find_next_jpeg_from_file(FILE *f, size_t *file_offset, size_t *frame_start_in_buf, size_t *frame_len, 
                                      uint8_t *buf, size_t buf_size, size_t *buf_valid_len, size_t *buf_offset)
{
    // 确保缓冲区有足够的数据来查找 JPEG 帧
    int read_attempts = 0;
    while (true) {
        // 如果缓冲区数据不足，从文件读取更多数据
        // 或者如果已处理的数据占用太多缓冲区空间，移动数据
        bool need_move = (*buf_offset > 0 && (*buf_valid_len - *buf_offset) < (buf_size / 4));
        if (*buf_offset >= *buf_valid_len || (*buf_valid_len - *buf_offset) < 4 || need_move) {
            // 移动剩余数据到缓冲区开头（保留可能的不完整 JPEG 标记）
            if (*buf_valid_len > 0 && *buf_offset > 0) {
                size_t remaining = *buf_valid_len - *buf_offset;
                if (remaining > 0) {
                    memmove(buf, buf + *buf_offset, remaining);
                    *buf_valid_len = remaining;
                    ESP_LOGD(TAG, "Moved %d bytes to buffer start, new buf_valid_len=%d", remaining, *buf_valid_len);
                } else {
                    *buf_valid_len = 0;
                }
                *buf_offset = 0;
            } else if (*buf_valid_len == 0) {
                *buf_offset = 0;
            }
            
            // 从文件读取新数据
            size_t to_read = buf_size - *buf_valid_len;
            if (to_read == 0) {
                // 缓冲区已满，尝试在现有数据中查找
                break;
            }
            
            size_t read_bytes = fread(buf + *buf_valid_len, 1, to_read, f);
            read_attempts++;
            if (read_bytes == 0) {
                if (feof(f)) {
                    // 文件结束，检查缓冲区中是否有完整的 JPEG
                    ESP_LOGI(TAG, "EOF reached, buf_valid_len=%d, buf_offset=%d", *buf_valid_len, *buf_offset);
                    if (*buf_valid_len > 0) {
                        size_t start = 0, len = 0;
                        if (find_next_jpeg(buf, *buf_valid_len, *buf_offset, &start, &len)) {
                            *frame_start_in_buf = start;
                            *frame_len = len;
                            long file_pos = ftell(f);
                            *file_offset = (file_pos >= 0) ? (file_pos - (*buf_valid_len - start)) : 0;
                            *buf_offset = start + len;
                            return true;
                        }
                    }
                    // 文件结束且没有找到 JPEG，返回 false
                    return false;
                } else if (ferror(f)) {
                    ESP_LOGE(TAG, "File read error: %s", strerror(errno));
                    return false;
                }
                // read_bytes == 0 但不是 EOF 也不是错误，可能是文件被截断
                if (read_attempts > 10) {
                    ESP_LOGW(TAG, "No data read after %d attempts", read_attempts);
                    return false;
                }
                // 继续尝试
                vTaskDelay(pdMS_TO_TICKS(1));
                continue;
            }
            *buf_valid_len += read_bytes;
            if (read_attempts <= 3) {
                // ESP_LOGI(TAG, "Read %d bytes, total buf_valid_len=%d", read_bytes, *buf_valid_len);
            }
        } else {
            // 缓冲区有足够数据，跳出循环进行查找
            break;
        }
    }
    
    // 在缓冲区中查找 JPEG 帧
    size_t start = 0, len = 0;
    // // 添加调试信息：检查从 buf_offset 开始的内容
    // if (*buf_offset < *buf_valid_len && *buf_offset + 4 <= *buf_valid_len) {
    //     ESP_LOGI(TAG, "Searching JPEG from offset %d/%d, bytes: %02X %02X %02X %02X", 
    //              *buf_offset, *buf_valid_len,
    //              buf[*buf_offset], buf[*buf_offset + 1], 
    //              buf[*buf_offset + 2], buf[*buf_offset + 3]);
    // } else {
    //     ESP_LOGW(TAG, "buf_offset (%d) >= buf_valid_len (%d), need to read more", *buf_offset, *buf_valid_len);
    // }
    
    // 先尝试查找完整的 JPEG 帧
    bool found_complete = find_next_jpeg(buf, *buf_valid_len, *buf_offset, &start, &len);
    
    // 如果没有找到完整的 JPEG 帧，但找到了起始标记，尝试读取更多数据
    // 循环读取直到找到完整的 JPEG 帧或文件结束
    int max_retries = 10;  // 最多重试10次，避免无限循环
    int retry_count = 0;
    while (!found_complete && retry_count < max_retries) {
        // 检查是否找到了 JPEG 起始标记（FF D8）
        size_t soi_pos = *buf_valid_len;
        for (size_t i = *buf_offset; i + 1 < *buf_valid_len; i++) {
            if (buf[i] == SOI1 && buf[i+1] == SOI2) {
                soi_pos = i;
                break;
            }
        }
        
        if (soi_pos < *buf_valid_len) {
            // 找到了起始标记，但结束标记不在缓冲区中
            // if (retry_count == 0) {
            //     ESP_LOGI(TAG, "Found JPEG SOI at offset %d, but EOI not in buffer, moving and reading more data", soi_pos);
            // }
            // 移动数据到缓冲区开头
            size_t remaining = *buf_valid_len - soi_pos;
            if (remaining > 0 && soi_pos > 0) {
                memmove(buf, buf + soi_pos, remaining);
                *buf_valid_len = remaining;
                *buf_offset = 0;
            }
            // 读取更多数据
            size_t to_read = buf_size - *buf_valid_len;
            if (to_read > 0 && !feof(f)) {
                size_t read_bytes = fread(buf + *buf_valid_len, 1, to_read, f);
                if (read_bytes > 0) {
                    *buf_valid_len += read_bytes;
                    // if (retry_count == 0) {
                    //     ESP_LOGI(TAG, "Read %d more bytes after move, new buf_valid_len=%d", read_bytes, *buf_valid_len);
                    // }
                    // 再次尝试查找
                    found_complete = find_next_jpeg(buf, *buf_valid_len, 0, &start, &len);
                    if (found_complete) {
                        // ESP_LOGI(TAG, "Found JPEG after retry %d: start=%d, len=%d", retry_count, start, len);
                        break;  // 找到了完整的 JPEG 帧，退出循环
                    } else {
                        // 检查是否找到了 SOI 但 EOI 仍然不在缓冲区中
                        bool has_soi = false;
                        for (size_t i = 0; i + 1 < *buf_valid_len; i++) {
                            if (buf[i] == SOI1 && buf[i+1] == SOI2) {
                                has_soi = true;
                                ESP_LOGD(TAG, "Retry %d: SOI found at offset %d, but EOI still not found", retry_count, i);
                                break;
                            }
                        }
                        if (!has_soi) {
                            ESP_LOGW(TAG, "Retry %d: No SOI found in buffer after move", retry_count);
                            break;  // 没有找到 SOI，退出循环
                        }
                    }
                    retry_count++;
                } else {
                    // 没有读取到数据，可能是文件结束
                    if (feof(f)) {
                        ESP_LOGI(TAG, "EOF reached while searching for JPEG EOI");
                    }
                    break;
                }
            } else {
                // 缓冲区已满或文件结束
                if (*buf_valid_len >= buf_size) {
                    // 缓冲区已满，但 JPEG 帧可能仍然在缓冲区中
                    // 再次尝试查找（可能之前查找时缓冲区还未满）
                    found_complete = find_next_jpeg(buf, *buf_valid_len, 0, &start, &len);
                    if (found_complete) {
                        ESP_LOGI(TAG, "Found JPEG after buffer full, start=%d, len=%d", start, len);
                    } else {
                        // JPEG 帧超过缓冲区大小，需要特殊处理
                        ESP_LOGW(TAG, "Buffer full (%d bytes) but JPEG frame not found. JPEG frame may be larger than buffer size.", *buf_valid_len);
                        // 检查是否找到了 JPEG 起始标记
                        if (buf[0] == SOI1 && buf[1] == SOI2) {
                            ESP_LOGI(TAG, "JPEG frame exceeds buffer size, using dynamic allocation");
                            // 使用动态分配来读取完整的 JPEG 帧
                            // 首先，尝试从当前位置读取更多数据来找到结束标记
                            long current_pos = ftell(f);
                            if (current_pos < 0) {
                                ESP_LOGE(TAG, "ftell failed");
                                break;
                            }
                            
                            // 从文件当前位置开始，查找 JPEG 结束标记
                            // 使用一个临时缓冲区来查找结束标记
                            uint8_t temp_buf[4096];  // 4KB 临时缓冲区
                            size_t jpeg_start_pos = current_pos - *buf_valid_len;  // JPEG 在文件中的起始位置
                            size_t bytes_read_so_far = *buf_valid_len;
                            
                            // 从当前位置继续读取，查找结束标记
                            bool found_eoi = false;
                            size_t eoi_offset = 0;
                            
                            // 先检查缓冲区中是否有结束标记（可能部分在缓冲区中）
                            for (size_t i = *buf_valid_len - 2; i > 0; i--) {
                                if (buf[i] == EOI1 && buf[i+1] == EOI2) {
                                    eoi_offset = i + 1;
                                    found_eoi = true;
                                    break;
                                }
                            }
                            
                            // 如果缓冲区中没有结束标记，继续从文件读取
                            if (!found_eoi) {
                                while (!feof(f) && bytes_read_so_far < (10 * 1024 * 1024)) {  // 最多读取 10MB
                                    size_t read_bytes = fread(temp_buf, 1, sizeof(temp_buf), f);
                                    if (read_bytes == 0) break;
                                    
                                    // 在临时缓冲区中查找结束标记
                                    for (size_t i = 0; i + 1 < read_bytes; i++) {
                                        if (temp_buf[i] == EOI1 && temp_buf[i+1] == EOI2) {
                                            eoi_offset = bytes_read_so_far + i + 1;
                                            found_eoi = true;
                                            break;
                                        }
                                    }
                                    
                                    if (found_eoi) break;
                                    bytes_read_so_far += read_bytes;
                                }
                            }
                            
                            if (found_eoi) {
                                // 找到了结束标记，计算 JPEG 帧的总长度
                                size_t jpeg_total_len = eoi_offset + 1;
                                ESP_LOGI(TAG, "Found JPEG EOI, total frame size: %d bytes", jpeg_total_len);
                                
                                // 重新定位到 JPEG 起始位置
                                fseek(f, jpeg_start_pos, SEEK_SET);
                                
                                // 动态分配内存来存储完整的 JPEG 帧
                                uint8_t *large_jpeg_buf = heap_caps_malloc(jpeg_total_len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                                if (large_jpeg_buf) {
                                    size_t read_total = fread(large_jpeg_buf, 1, jpeg_total_len, f);
                                    if (read_total == jpeg_total_len) {
                                        // 成功读取完整的 JPEG 帧
                                        *frame_start_in_buf = 0;  // 在动态缓冲区中，起始位置是 0
                                        *frame_len = jpeg_total_len;
                                        // 将动态缓冲区的内容复制到主缓冲区（如果可能）
                                        // 或者，直接使用动态缓冲区（需要修改调用代码）
                                        // 这里我们使用一个特殊标记：如果 frame_len > buf_size，说明使用了动态缓冲区
                                        // 但是，当前的实现不支持这个，所以我们需要将数据复制回主缓冲区
                                        // 或者，修改调用代码来处理这种情况
                                        
                                        // 由于主缓冲区可能无法容纳，我们需要特殊处理
                                        // 暂时先跳过这个帧，或者尝试解码
                                        ESP_LOGW(TAG, "Large JPEG frame (%d bytes) requires special handling", jpeg_total_len);
                                        free(large_jpeg_buf);
                                        // 暂时跳过这个帧，继续查找下一个
                                        // 重新定位到结束标记之后
                                        fseek(f, jpeg_start_pos + jpeg_total_len, SEEK_SET);
                                        *buf_valid_len = 0;
                                        *buf_offset = 0;
                                        // 重新读取数据到缓冲区
                                        size_t initial_read = fread(buf, 1, buf_size, f);
                                        if (initial_read > 0) {
                                            *buf_valid_len = initial_read;
                                            *buf_offset = 0;
                                            // 继续查找下一个 JPEG 帧
                                            continue;
                                        } else {
                                            break;
                                        }
                                    } else {
                                        free(large_jpeg_buf);
                                    }
                                } else {
                                    ESP_LOGE(TAG, "Failed to allocate memory for large JPEG frame");
                                }
                            } else {
                                ESP_LOGW(TAG, "Could not find JPEG EOI, frame may be corrupted or too large");
                            }
                        }
                    }
                } else if (feof(f)) {
                    // 文件结束，但可能缓冲区中还有最后一个 JPEG 帧
                    found_complete = find_next_jpeg(buf, *buf_valid_len, 0, &start, &len);
                    if (found_complete) {
                        ESP_LOGI(TAG, "Found JPEG at EOF, start=%d, len=%d", start, len);
                    }
                }
                break;
            }
        } else {
            // 没有找到起始标记
            break;
        }
    }
    
    if (retry_count >= max_retries) {
        ESP_LOGW(TAG, "Max retries reached while searching for JPEG frame");
    }
    
    if (found_complete) {
        // 检查 JPEG 帧是否完全在缓冲区中
        if (start + len <= *buf_valid_len) {
            *frame_start_in_buf = start;
            *frame_len = len;
            long file_pos = ftell(f);
            *file_offset = (file_pos >= 0) ? (file_pos - (*buf_valid_len - start)) : 0;
            *buf_offset = start + len;
            // ESP_LOGI(TAG, "Found JPEG: start=%d, len=%d, new buf_offset=%d", start, len, *buf_offset);
            return true;
        } else {
            // JPEG 帧跨越缓冲区边界，需要读取更多数据（这种情况较少见）
            ESP_LOGW(TAG, "JPEG frame spans buffer (start=%d, len=%d, buf_valid_len=%d), need larger buffer", 
                     start, len, *buf_valid_len);
            // 尝试读取更多数据
            size_t needed = start + len - *buf_valid_len;
            size_t to_read = (needed < (buf_size - *buf_valid_len)) ? needed : (buf_size - *buf_valid_len);
            if (to_read > 0) {
                size_t read_bytes = fread(buf + *buf_valid_len, 1, to_read, f);
                *buf_valid_len += read_bytes;
                if (read_bytes == to_read && start + len <= *buf_valid_len) {
                    *frame_start_in_buf = start;
                    *frame_len = len;
                    long file_pos = ftell(f);
                    *file_offset = (file_pos >= 0) ? (file_pos - (*buf_valid_len - start)) : 0;
                    *buf_offset = start + len;
                    return true;
                }
            }
            return false;
        }
    }
    
    // 没有找到 JPEG 帧，但是如果缓冲区还有空间，尝试读取更多数据
    ESP_LOGW(TAG, "No JPEG found in buffer (offset=%d, valid_len=%d), remaining=%d", 
             *buf_offset, *buf_valid_len, *buf_valid_len - *buf_offset);
    
    // 如果缓冲区还有空间，尝试读取更多数据
    if (*buf_valid_len < buf_size && !feof(f)) {
        size_t to_read = buf_size - *buf_valid_len;
        size_t read_bytes = fread(buf + *buf_valid_len, 1, to_read, f);
        if (read_bytes > 0) {
            *buf_valid_len += read_bytes;
            ESP_LOGI(TAG, "Read additional %d bytes, trying again", read_bytes);
            // 递归调用自己，但限制递归深度
            static int retry_count = 0;
            if (retry_count < 3) {
                retry_count++;
                bool result = find_next_jpeg_from_file(f, file_offset, frame_start_in_buf, frame_len, 
                                                       buf, buf_size, buf_valid_len, buf_offset);
                retry_count--;
                return result;
            }
        }
    }
    
    return false;
}

static void mjpeg_play_task(void *pv)
{
    play_args_t *args = (play_args_t *)pv;
    if (!args) { vTaskDelete(NULL); return; }

    ESP_LOGI(TAG, "MJPEG play start: %s (fps=%d) SPI=%d (streaming from SD card)", args->path, args->target_fps, panel_ctx.is_spi);
    Log_For_Size = false;
    
    // 打开文件进行流式读取
    FILE *f = fopen(args->path, "rb");
    if (!f) { 
        ESP_LOGE(TAG, "fopen fail: %s", args->path);
        goto cleanup_and_exit;
    }
    
    // 检查文件大小
    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    ESP_LOGI(TAG, "File opened, size: %ld bytes", file_size);
    
    if (file_size <= 0) {
        ESP_LOGE(TAG, "Invalid file size: %ld", file_size);
        fclose(f);
        goto cleanup_and_exit;
    }
    
    // 使用固定大小的缓冲区进行流式读取（256KB，以支持更大的 JPEG 帧）
    const size_t stream_buf_size = 64 * 1024;//256 * 1024; 降低视频质量,这里就不用写太高了
    uint8_t *stream_buf = heap_caps_malloc(stream_buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!stream_buf) { 
        ESP_LOGE(TAG, "alloc stream_buf fail");
        fclose(f);
        goto cleanup_and_exit;
    }
    
    size_t buf_valid_len = 0;  // 缓冲区中有效数据的长度
    size_t buf_offset = 0;      // 当前在缓冲区中的偏移
    size_t file_offset = 0;     // 文件中的偏移（用于循环）
    
    // 预读一些数据到缓冲区
    size_t initial_read = fread(stream_buf, 1, stream_buf_size, f);
    buf_valid_len = initial_read;
    buf_offset = 0;
    ESP_LOGI(TAG, "Initial read: %d bytes", initial_read);
    
    if (initial_read == 0) {
        ESP_LOGE(TAG, "Failed to read initial data from file");
        free(stream_buf);
        fclose(f);
        goto cleanup_and_exit;
    }

    // DSI path: get framebuffers and prepare semaphores & callback
    if (!panel_ctx.is_spi) {
        esp_err_t er = esp_lcd_dpi_panel_get_frame_buffer(panel_ctx.panel, 2, &panel_ctx.fb1, &panel_ctx.fb2);
        if (er != ESP_OK) {
            ESP_LOGE(TAG, "get_frame_buffer fail: %s", esp_err_to_name(er));
            free(stream_buf);
            fclose(f);
            goto cleanup_and_exit;
        }
        if (!panel_ctx.buf_mutex) panel_ctx.buf_mutex = xSemaphoreCreateMutex();
        // Note: We don't register VSYNC callback to avoid overriding LVGL adapter's callback.
        // For MIPI DSI framebuffer mode, frames are automatically displayed after being written.
        panel_ctx.fb_current = false;
    } else {
        // SPI path: ensure panel info present
        if (!panel_ctx.panel) {
            ESP_LOGE(TAG, "SPI: panel handle not set");
            free(stream_buf);
            fclose(f);
            goto cleanup_and_exit;
        }
    }

    int played = 0;
    uint32_t interval_ms = (args->target_fps > 0) ? (1000 / args->target_fps) : 40;
    ESP_LOGI(TAG, "interval_ms: %d", interval_ms);

    int frame_count = 0;
    int fps = 0;
    int64_t fps_last_time = esp_timer_get_time();

    int frame_search_count = 0;
    while (!stop_play_flag) {
        if (!is_playing) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        frame_search_count++;
        if (frame_search_count == 1) {
            // 第一次查找，打印缓冲区前几个字节用于调试
            ESP_LOGI(TAG, "First frame search, buf_valid_len=%d, first bytes: %02X %02X %02X %02X", 
                     buf_valid_len, 
                     buf_valid_len > 0 ? stream_buf[0] : 0,
                     buf_valid_len > 1 ? stream_buf[1] : 0,
                     buf_valid_len > 2 ? stream_buf[2] : 0,
                     buf_valid_len > 3 ? stream_buf[3] : 0);
        }
        
        size_t frame_start_in_buf = 0, frame_len = 0;
        bool ok = find_next_jpeg_from_file(f, &file_offset, &frame_start_in_buf, &frame_len, 
                                           stream_buf, stream_buf_size, &buf_valid_len, &buf_offset);
        if (!ok) {
            // 文件结束，检查是否需要循环播放
            if (feof(f)) {
                ESP_LOGI(TAG, "File end reached, played: %d/%d", played, args->play_times);
            } else {
                ESP_LOGW(TAG, "Failed to find JPEG frame (attempt %d), buf_valid_len: %d, buf_offset: %d", 
                         frame_search_count, buf_valid_len, buf_offset);
                // 打印缓冲区前几个字节用于调试
                if (buf_valid_len > 0) {
                    ESP_LOGW(TAG, "Buffer start: %02X %02X %02X %02X", 
                             stream_buf[0], stream_buf[1], stream_buf[2], stream_buf[3]);
                }
            }
            played++;
            if (args->play_times != -1 && played >= args->play_times) {
                ESP_LOGI(TAG, "Play times reached, exiting");
                break;
            }
            
            // 重新打开文件进行循环播放
            ESP_LOGI(TAG, "Looping playback, resetting file");
            fseek(f, 0, SEEK_SET);
            buf_valid_len = 0;
            buf_offset = 0;
            file_offset = 0;
            frame_search_count = 0;
            // 重新预读数据
            size_t initial_read = fread(stream_buf, 1, stream_buf_size, f);
            if (initial_read > 0) {
                buf_valid_len = initial_read;
                buf_offset = 0;
                ESP_LOGI(TAG, "Re-read initial data: %d bytes", initial_read);
            } else {
                ESP_LOGE(TAG, "Failed to re-read file");
                break;
            }
            continue;
        }
        
        // ESP_LOGI(TAG, "Found JPEG frame #%d: start=%d, len=%d", frame_search_count, frame_start_in_buf, frame_len);

        // decode header, then image
        jpeg_decode_picture_info_t info;
        esp_err_t er = jpeg_decoder_get_info(stream_buf + frame_start_in_buf, frame_len, &info);
        if (er != ESP_OK) {
            ESP_LOGW(TAG, "jpeg info fail, skip");
            continue;
        }

        // Determine decode format for this frame:
        bool use_rgb888 = false;
        if (panel_ctx.is_spi) {
            // SPI must use RGB565
            use_rgb888 = false;
        } else {
            // MIPI/DSI: follow global setting
            use_rgb888 = g_jpeg_use_rgb888;
        }
        size_t frame_bytes = (size_t)(panel_ctx.panel_w) * (size_t)(panel_ctx.panel_h) * (use_rgb888 ? 3 : 2);

        if (!panel_ctx.is_spi) {
            // DSI path
            void *target_fb = panel_ctx.fb_current ? panel_ctx.fb2 : panel_ctx.fb1;
            bool direct_decode = (panel_ctx.fb_size != 0 && panel_ctx.fb_size == frame_bytes);

            // 检查 framebuffer 是否有效
            if (direct_decode && target_fb == NULL) {
                ESP_LOGE(TAG, "target_fb is NULL, cannot direct decode");
                continue;
            }

            uint8_t *decode_buf = NULL;
            bool need_free_decode_buf = false;
            if(!Log_For_Size){
                Log_For_Size = true;
                ESP_LOGI(TAG, "direct_decode: %d", direct_decode);
                ESP_LOGI(TAG, "panel_ctx.width: %d , panel_ctx.height: %d , info.width: %d , info.height: %d", panel_ctx.panel_w,panel_ctx.panel_h ,info.width,info.height);
            }
            if (direct_decode) {
                decode_buf = (uint8_t *)target_fb;
            } else {
                jpeg_decode_memory_alloc_cfg_t mem_cfg = { .buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER };
                decode_buf = jpeg_alloc_decoder_mem(frame_bytes, &mem_cfg, NULL);
                if (!decode_buf) {
                    ESP_LOGE(TAG, "alloc decode_buf fail; skip frame");
                    continue;
                }
                need_free_decode_buf = true;
            }

            er = decode_to_rgb(stream_buf + frame_start_in_buf, frame_len, decode_buf, frame_bytes, (uint32_t*)&info.width, (uint32_t*)&info.height, use_rgb888);
            if (er != ESP_OK) {
                ESP_LOGE(TAG, "decode fail for frame #%d (skipping, will continue)", frame_search_count);
                if (need_free_decode_buf) free(decode_buf);
                continue;  // 跳过这个帧，继续播放下一个帧
            }

            if (!direct_decode) {
                if (panel_ctx.buf_mutex) xSemaphoreTake(panel_ctx.buf_mutex, portMAX_DELAY);
                // If framebuffer stride/layout equals image contiguous, one memcpy is fine. Otherwise per-line copy.
                memcpy(target_fb, decode_buf, frame_bytes);
                if (panel_ctx.buf_mutex) xSemaphoreGive(panel_ctx.buf_mutex);
                if (need_free_decode_buf) free(decode_buf);
            }

            // switch buffer (we wrote to 'target_fb' so flip)
            panel_ctx.fb_current = !panel_ctx.fb_current;

            // For MIPI DSI framebuffer mode, frames are automatically displayed after being written.
            // Frame rate is controlled by the timing logic below (interval_ms).
        } else {
            // SPI path: decode to temp and slice-transfer
            // Ensure decode is RGB565 (SPI expects 2 bytes/pixel)
            size_t temp_frame_bytes = (size_t)info.width * (size_t)info.height * 2; // force rgb565 bytes
            jpeg_decode_memory_alloc_cfg_t mem_cfg = { .buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER };
            uint8_t *temp_buf = jpeg_alloc_decoder_mem(temp_frame_bytes, &mem_cfg, &temp_frame_bytes);
            if (!temp_buf) {
                ESP_LOGE(TAG, "alloc temp_buf fail; skip");
                continue;
            }

            // decode directly as rgb565 (faster) - pass use_rgb888=false
            er = decode_to_rgb(stream_buf + frame_start_in_buf, frame_len, temp_buf, temp_frame_bytes, (uint32_t*)&info.width, (uint32_t*)&info.height, false);
            if (er != ESP_OK) {
                ESP_LOGE(TAG, "decode fail for frame #%d (skipping, will continue)", frame_search_count);
                free(temp_buf);
                continue;  // 跳过这个帧，继续播放下一个帧
            }

            int dst_x = 0, dst_y = 0;
            if (info.width < panel_ctx.panel_w) dst_x = (panel_ctx.panel_w - info.width) / 2;
            if (info.height < panel_ctx.panel_h) dst_y = (panel_ctx.panel_h - info.height) / 2;

            int chunk_lines = 16; // tune per your SPI bandwidth
            int width = info.width;
            for (int y = 0; y < info.height; y += chunk_lines) {
                if (stop_play_flag) break;
                int lines = (y + chunk_lines <= info.height) ? chunk_lines : (info.height - y);
                uint8_t *src = temp_buf + (size_t)y * width * 2;
                esp_err_t r = esp_lcd_panel_draw_bitmap(panel_ctx.panel, dst_x, dst_y + y, dst_x + width, dst_y + y + lines, src);
                if (r != ESP_OK) {
                    ESP_LOGW(TAG, "SPI draw_bitmap fail: %s", esp_err_to_name(r));
                }
                // small delay to allow DMA to progress and avoid hogging CPU
                vTaskDelay(pdMS_TO_TICKS(1));
            }

            free(temp_buf);
        }

        // Frame timing control
        uint64_t current_time = esp_timer_get_time() / 1000; // Convert to ms
        uint32_t elapsed_time = current_time - last_frame_time;
        uint32_t sleep_time = 0;

        if (elapsed_time < interval_ms) {
            sleep_time = interval_ms - elapsed_time;
            vTaskDelay(pdMS_TO_TICKS(sleep_time));
        }

        last_frame_time = current_time + sleep_time;

        // FPS counting & display
        frame_count++;
        int64_t now = esp_timer_get_time();
        if (now - fps_last_time >= 500000) { // 0.5s
            int64_t elapsed_us = now - fps_last_time;
            fps = (frame_count * 1000000 + elapsed_us / 2) / elapsed_us;
            frame_count = 0;
            fps_last_time = now;
            if (show_mjpeg_fps_en && fps_label) {
                snprintf(fps_update_buf, sizeof(fps_update_buf), "FPS: %d", fps);
                lv_async_call(fps_label_update_cb, fps_update_buf);
            }
        }

        // quick yield to avoid WDT hog if something stuck
        vTaskDelay(pdMS_TO_TICKS(1));
    } // end while

    // ----- cleanup before exit -----
    if (!panel_ctx.is_spi && panel_ctx.panel) {
        // 1) delete buf mutex
        if (panel_ctx.buf_mutex) {
            vSemaphoreDelete(panel_ctx.buf_mutex);
            panel_ctx.buf_mutex = NULL;
        }

        // 4) clear fb pointers
        panel_ctx.fb1 = NULL;
        panel_ctx.fb2 = NULL;
    }

    // 关闭文件和释放缓冲区
    if (f) {
        fclose(f);
        f = NULL;
    }
    if (stream_buf) {
        free(stream_buf);
        stream_buf = NULL;
    }

cleanup_and_exit:
    stop_play_flag = true;
    mjpeg_play_task_handle = NULL;
    if (args) {
        free(args);
        args = NULL;
    }
    ESP_LOGI(TAG, "MJPEG play task exited");
    TFT_LCD_LVGL_Resume_Flush();
    is_playing = false;
    vTaskDelete(NULL);
}

// ---------- Start/Stop/IsPlaying ----------
esp_err_t TFT_LCD_JPEG_Start_Frames_Playback(const char *path, const int play_times, const int target_fps)
{
    if (mjpeg_play_task_handle != NULL) return ESP_ERR_NOT_SUPPORTED;
    if (!path || strlen(path) == 0) return ESP_ERR_INVALID_ARG;
    if (!panel_ctx.panel) {
        ESP_LOGE(TAG, "panel handle not set. Call TFT_LCD_JPEG_Set_Panel_Handle() first.");
        return ESP_ERR_INVALID_STATE;
    }

    if (is_playing) return ESP_OK;

    play_args_t *args = malloc(sizeof(play_args_t));
    if (!args) return ESP_ERR_NO_MEM;
    memset(args, 0, sizeof(play_args_t));
    strncpy(args->path, path, sizeof(args->path)-1);
    args->play_times = play_times;
    args->target_fps = target_fps; // your requested FPS

    stop_play_flag = false;
    is_playing = true;

    // create mutex lazily if needed for DSI path
    if (!panel_ctx.is_spi) {
        if (!panel_ctx.buf_mutex) panel_ctx.buf_mutex = xSemaphoreCreateMutex();
    }

    BaseType_t r = xTaskCreate(mjpeg_play_task, "MJPEG_Play", 12*1024, args, 5, &mjpeg_play_task_handle);
    if (r != pdPASS) {
        free(args);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void TFT_LCD_JPEG_Stop_Frames_Playback()
{
    if (stop_play_flag == true) return;
    // non-blocking request to stop
    stop_play_flag = true;

    // Wait for playback to stop
    while (is_playing) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    ESP_LOGI(TAG, "Requested MJPEG stop (non-blocking)");
}

bool TFT_LCD_JPEG_Is_Playing()
{
    return mjpeg_play_task_handle != NULL;
}

// ---------- show FPS ----------
void TFT_LCD_JPEG_Show_FPS(bool state)
{
    show_mjpeg_fps_en = state;
    if (fps_label) {
        if (TFT_LCD_LVGL_Lock(-1)) {
            if (state) lv_obj_clear_flag(fps_label, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(fps_label, LV_OBJ_FLAG_HIDDEN);
            TFT_LCD_LVGL_Unlock();
        }
    }
}


/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       获取 JPEG 解码器句柄
 * @param       NA
 * @return      jpeg_decoder_handle_t 解码器句柄
 * @exception   NA
 * @property    获取 JPEG 解码器句柄
—————————————————————————————————————————————————————————————————————————————————*/ 
jpeg_decoder_handle_t TFT_LCD_JPEG_Get_Handle(void)
{
    return jpgd_handle;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       设置 JPEG 解码器句柄
 * @param       decoder_handle 解码器句柄
 * @return      NA
 * @exception   NA
 * @property    设置 JPEG 解码器句柄
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_LCD_JPEG_Set_Decoder_Handle(jpeg_decoder_handle_t decoder_handle)
{
    jpgd_handle = decoder_handle;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       获取面板信息
 * @param       panel_w 面板宽度
 * @param       panel_h 面板高度
 * @param       is_spi 是否是 SPI 接口
 * @param       use_rgb888 是否使用 RGB888
 * @return      NA
 * @exception   NA
 * @property    获取面板信息
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_LCD_JPEG_Get_Panel_Info( uint16_t *panel_w, uint16_t *panel_h, bool *is_spi, bool *use_rgb888)
{
    *panel_w = panel_ctx.panel_w;
    *panel_h = panel_ctx.panel_h;
    *is_spi = panel_ctx.is_spi;
    *use_rgb888 = panel_ctx.is_spi?false:true;
}