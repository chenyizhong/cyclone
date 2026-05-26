#include "TFT_AVI_Player.h"
#include "TFT_Audio_Player.h"

#include "TFT_LCD_HAL.h"
#include "TFT_LCD_JPEG.h"
// #include "GUI_Config.h"
#include "avi_player.h"
#include "driver/jpeg_decode.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

static const char *TAG = "TFT_AVI_Player";

// AVI 播放器句柄
static avi_player_handle_t avi_handle = NULL;

// 视频帧显示相关
static SemaphoreHandle_t video_mutex = NULL;

// 播放状态
static volatile bool is_playing = false;
static volatile bool loop_enabled = false;  // 循环播放标志

static char *current_filename = NULL;       // 当前播放的文件名

// 性能统计
static uint32_t frame_skip_count = 0;      // 跳过的帧数
static uint32_t frame_process_count = 0;   // 处理的帧数
static int64_t total_process_time_us = 0;  // 总处理时间（微秒）

// 音频性能统计
static uint32_t audio_write_count = 0;     // 音频写入次数
static uint32_t audio_timeout_count = 0;   // 音频超时次数
static uint32_t audio_lost_bytes = 0;      // 丢失的音频字节数
static bool Log_For_Size = false;

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器初始化视频解码器
 * @param       NA
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 AVI 播放器初始化视频解码器
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t video_decoder_init(void)
{
    video_mutex = xSemaphoreCreateMutex();
    ESP_LOGI(TAG, "Video decoder initialized");
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器反初始化视频解码器
 * @param       NA
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器反初始化视频解码器
—————————————————————————————————————————————————————————————————————————————————*/
static void video_decoder_deinit(void)
{
    if (TFT_LCD_JPEG_Get_Handle()) {
        jpeg_del_decoder_engine(TFT_LCD_JPEG_Get_Handle());
    }
    if (video_mutex) {
        vSemaphoreDelete(video_mutex);
        video_mutex = NULL;
    }
}




/** ——————————————————————————————————————————————————————————————————————————————  
 * @brief       核心组件 AVI 播放器视频帧回调函数
 * @param       data 视频帧数据
 * @param       arg 用户上下文
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器视频帧回调函数 将 MJPEG 视频帧解码并显示到 LCD
—————————————————————————————————————————————————————————————————————————————————*/
static void video_frame_callback(frame_data_t *data, void *arg)
{
    if (!data || data->type != FRAME_TYPE_VIDEO) {
        return;
    }

    // 检查数据是否有效
    if (!data->data || data->data_bytes == 0) {
        ESP_LOGD(TAG, "Empty video frame, skipping");
        return;
    }

    if (data->video_info.frame_format != FORMAT_MJEPG) {
        ESP_LOGW(TAG, "Unsupported video format: %d", data->video_info.frame_format);
        return;
    }

    // 使用非阻塞方式获取互斥锁，避免阻塞太久导致帧率下降
    // 对于25fps，每帧只有40ms，不能等待太久
    // 如果获取不到锁，直接跳过这一帧，避免阻塞
    if (xSemaphoreTake(video_mutex, 0) != pdTRUE) {
        // 直接跳过，不等待，保持流畅度
        frame_skip_count++;
        return;
    }
    
    frame_process_count++;

    // 记录开始处理时间
    int64_t frame_start_time = esp_timer_get_time();
    
    // 早期性能检查：如果上一帧处理时间过长，跳过这一帧以保持流畅
    static int64_t last_frame_end_time_us = 0;
    static int64_t last_frame_process_time_ms = 0;
    if (last_frame_end_time_us > 0) {
        int64_t time_since_last_frame = (frame_start_time - last_frame_end_time_us) / 1000; // ms
        // 跳帧策略：只在极端情况下跳帧，避免黑屏
        // 1. 如果上一帧处理时间 > 100ms（严重超时），跳过这一帧
        // 2. 如果距离上一帧时间 < 5ms（帧来得异常快），跳过这一帧
        // 放宽阈值，避免过度跳帧导致黑屏
            if (last_frame_process_time_ms > 100 || (time_since_last_frame > 0 && time_since_last_frame < 5)) {
            frame_skip_count++;
            xSemaphoreGive(video_mutex);
            return;
        }
    }

    // 获取面板句柄和分辨率
    esp_lcd_panel_handle_t panel = g_panel_handle;
    if (!panel) {
        ESP_LOGE(TAG, "Panel handle is NULL");
        xSemaphoreGive(video_mutex);
        return;
    }

    uint16_t panel_w;
    uint16_t panel_h;
    bool is_spi;
    bool use_rgb888;
    TFT_LCD_JPEG_Get_Panel_Info(&panel_w, &panel_h, &is_spi, &use_rgb888);
    // 调试日志：确认使用的路径
    static bool path_logged = false;
    if (!path_logged) {
        ESP_LOGI(TAG, "Video path: %s (panel: %dx%d)", is_spi ? "SPI" : "DSI", panel_w, panel_h);
        path_logged = true;
    }
    // 设置面板句柄（如果还没有设置）
    static bool panel_handle_set = false;
    static bool fb_initialized = false;
    if (!panel_handle_set) {
        size_t fb_size = (size_t)panel_w * (size_t)panel_h * (use_rgb888 ? 3 : 2); // RGB565
        esp_err_t ret = TFT_LCD_JPEG_Set_Panel_Handle(panel, fb_size, is_spi, panel_w, panel_h);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Failed to set panel handle: %s", esp_err_to_name(ret));
            xSemaphoreGive(video_mutex);
            return;
        }
        panel_handle_set = true;
        ESP_LOGI(TAG, "Panel handle set: %"PRIu16"x%"PRIu16, panel_w, panel_h);
    }

    // 初始化帧缓冲区（仅对 DSI 路径）
    if (!is_spi && !fb_initialized) {
        extern esp_lcd_panel_handle_t g_panel_handle;
        void *fb1 = NULL, *fb2 = NULL;
        esp_err_t ret = esp_lcd_dpi_panel_get_frame_buffer(panel, 2, &fb1, &fb2);
        if (ret == ESP_OK && fb1 && fb2) {
            // Note: We don't register VSYNC callback to avoid overriding LVGL adapter's callback.
            // For MIPI DSI framebuffer mode, frames are automatically displayed after being written.
            
            fb_initialized = true;
            ESP_LOGI(TAG, "Framebuffers initialized: fb1=%p, fb2=%p", fb1, fb2);
        }
    }

    // 复用 mjpeg_play_task 中的解码和显示逻辑
    // 1. 获取 JPEG 信息
    jpeg_decode_picture_info_t info;
    esp_err_t ret = jpeg_decoder_get_info(data->data, data->data_bytes, &info);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to get JPEG info: %s", esp_err_to_name(ret));
        xSemaphoreGive(video_mutex);
        return;
    }



    // 2. 确定解码格式（复用 mjpeg_play_task 的逻辑）
    size_t frame_bytes = (size_t)(panel_w) * (size_t)(panel_h) * (use_rgb888 ? 3 : 2);
    
    int display_width = info.width;
    int display_height = info.height;

    // 3. 解码和显示（复用 mjpeg_play_task 的核心逻辑）
    if (is_spi) {
        // SPI 路径：复用 mjpeg_play_task 中的 SPI 显示逻辑
        size_t temp_frame_bytes = (size_t)info.width * (size_t)info.height * 2; // RGB565
        jpeg_decode_memory_alloc_cfg_t mem_cfg = { .buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER };
        uint8_t *temp_buf = jpeg_alloc_decoder_mem(temp_frame_bytes, &mem_cfg, &temp_frame_bytes);
        if (!temp_buf) {
            ESP_LOGE(TAG, "Failed to allocate temp buffer");
            xSemaphoreGive(video_mutex);
            return;
        }

        // 使用 TFT_LCD_JPEG 中的 decode_to_rgb 函数（需要访问，但它是静态的）
        // 这里我们直接使用 jpeg_decoder_process
        jpeg_decode_cfg_t decode_cfg = {
            .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
            .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
            .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
        };
        uint32_t decoded_size = temp_frame_bytes;
        ret = jpeg_decoder_process(TFT_LCD_JPEG_Get_Handle(), &decode_cfg, data->data, data->data_bytes, 
                                    temp_buf, temp_frame_bytes, &decoded_size);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Decode failed: %s", esp_err_to_name(ret));
            free(temp_buf);
            xSemaphoreGive(video_mutex);
            return;
        }

        uint8_t *display_buf = temp_buf;
        
        // 显示（复用 mjpeg_play_task 的 SPI 显示逻辑）
        int dst_x = 0, dst_y = 0;
        if (display_width < panel_w) dst_x = (panel_w - display_width) / 2;
        if (display_height < panel_h) dst_y = (panel_h - display_height) / 2;

        // 优化：大幅增加块大小，完全移除延迟以提高性能
        // 对于25fps播放，每帧只有40ms，必须尽可能快
        int chunk_lines = 64;  // 增加到64行，大幅减少循环次数
        int width = display_width;
        for (int y = 0; y < display_height; y += chunk_lines) {
            int lines = (y + chunk_lines <= display_height) ? chunk_lines : (display_height - y);
            uint8_t *src = display_buf + (size_t)y * width * 2;
            esp_err_t r = esp_lcd_panel_draw_bitmap(panel, dst_x, dst_y + y, dst_x + width, dst_y + y + lines, src);
            if (r != ESP_OK) {
                ESP_LOGW(TAG, "SPI draw_bitmap fail: %s", esp_err_to_name(r));
            }
            // 完全移除延迟，让DMA自行处理
            // 如果DMA跟不上，系统会自动处理
        }
        

        free(temp_buf);
    } else {  
        // DSI 路径：复用 mjpeg_play_task 中的 DSI 显示逻辑
        void *fb1 = NULL, *fb2 = NULL;
        ret = esp_lcd_dpi_panel_get_frame_buffer(panel, 2, &fb1, &fb2);
        if (ret != ESP_OK || !fb1 || !fb2) {
            ESP_LOGE(TAG, "Failed to get framebuffers: %s", esp_err_to_name(ret));
            xSemaphoreGive(video_mutex);
            return;
        }

        // 使用双缓冲，选择目标缓冲区
        static bool fb_toggle = false;
        void *target_fb = fb_toggle ? fb2 : fb1;
        fb_toggle = !fb_toggle;

        // 检查是否可以直接解码到帧缓冲区
        size_t effective_fb_size = (size_t)panel_w * (size_t)panel_h * (use_rgb888 ? 3 : 2); // RGB565
        bool direct_decode = (effective_fb_size == frame_bytes);

        uint8_t *decode_buf = NULL;
        bool need_free = false;
         
        if(!Log_For_Size){
            Log_For_Size = true;
            ESP_LOGI(TAG, "direct_decode: %d", direct_decode);
            ESP_LOGI(TAG, "panel_ctx.width: %d , panel_ctx.height: %d , info.width: %d , info.height: %d", panel_w,panel_h ,info.width,info.height);
        }
        if (direct_decode) {
            decode_buf = (uint8_t *)target_fb;
        } else {
            ESP_LOGE(TAG, "Must Be Direct Decode, Else It will be very slow. if it 1920*1080 ,please paly a 1920*1072 vedio");

            jpeg_decode_memory_alloc_cfg_t mem_cfg = { .buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER };
            size_t allocated_size = frame_bytes;
            decode_buf = jpeg_alloc_decoder_mem(frame_bytes, &mem_cfg, &allocated_size);
            if (!decode_buf) {
                ESP_LOGE(TAG, "Failed to allocate decode buffer.Please Check TFT_LCD_JPEG_Set_Panel_Handle() has set?");
                xSemaphoreGive(video_mutex);
                return;
            }
            need_free = true;
        }

        // 解码
        int64_t decode_start = esp_timer_get_time();
        jpeg_decode_cfg_t decode_cfg = {
            .output_format = use_rgb888 ? JPEG_DECODE_OUT_FORMAT_RGB888 : JPEG_DECODE_OUT_FORMAT_RGB565,
            // RGB565 使用 RGB，RGB888 使用 BGR（LVGL 驱动可能会转换）
            .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
            .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
        };
        uint32_t decoded_size = frame_bytes;
        ret = jpeg_decoder_process(TFT_LCD_JPEG_Get_Handle(), &decode_cfg, data->data, data->data_bytes, 
                                    decode_buf, frame_bytes, &decoded_size);
        int64_t decode_time_ms = (esp_timer_get_time() - decode_start) / 1000;
        
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Decode failed: %s", esp_err_to_name(ret));
            if (need_free) free(decode_buf);
            xSemaphoreGive(video_mutex);
            return;
        }

        // 性能检查：如果解码已经耗时过长，跳过旋转和显示
        // 提高阈值到30ms，避免过度跳帧导致黑屏
        if (decode_time_ms > 30) {
            ESP_LOGD(TAG, "Decode too slow (%lld ms), skipping frame", decode_time_ms);
            frame_skip_count++;
            if (need_free) free(decode_buf);
            xSemaphoreGive(video_mutex);
            return;
        }
        
        // 每100帧输出一次解码时间统计
        static uint32_t decode_count = 0;
        static int64_t total_decode_time_ms = 0;
        decode_count++;
        total_decode_time_ms += decode_time_ms;
        if (decode_count % 100 == 0) {
            int64_t avg_decode_time = total_decode_time_ms / decode_count;
            ESP_LOGI(TAG, "Decode performance: avg=%lld ms, last=%lld ms", avg_decode_time, decode_time_ms);
        }

        uint8_t *final_buf = decode_buf;
        
        // 复制到帧缓冲区（如果需要）
        if (!direct_decode) {
            int64_t copy_start = esp_timer_get_time();
            size_t fb_bytes = (size_t)panel_w * (size_t)panel_h * 2;
            
            // 优化：如果视频尺寸等于面板尺寸，直接复制整个缓冲区（最快）
            if (display_width == panel_w && display_height == panel_h) {
                memcpy(target_fb, final_buf, frame_bytes);
            } else {
                // 需要居中显示，计算显示位置
                int dst_x = (panel_w - display_width) / 2;
                int dst_y = (panel_h - display_height) / 2;
                if (dst_x < 0) dst_x = 0;
                if (dst_y < 0) dst_y = 0;

                int copy_width = (display_width <= panel_w) ? display_width : panel_w;
                int copy_height = (display_height <= panel_h) ? display_height : panel_h;
                
                // 如果视频没有填满整个屏幕，需要清零整个缓冲区
                if (copy_width < panel_w || copy_height < panel_h) {
                    memset(target_fb, 0, fb_bytes);
                }

                uint8_t *dst = (uint8_t *)target_fb;
                uint8_t *src = final_buf;
                int fb_stride = panel_w * 2;
                int frame_stride = display_width * 2;
                int copy_stride = copy_width * 2;

                dst += (size_t)dst_y * fb_stride + (size_t)dst_x * 2;
                for (int y = 0; y < copy_height; y++) {
                    memcpy(dst, src, copy_stride);
                    dst += fb_stride;
                    src += frame_stride;
                }
            }
            

            if (need_free) {
                free(decode_buf);
            }
            
            // 记录复制耗时
            int64_t copy_time_ms = (esp_timer_get_time() - copy_start) / 1000;
            static uint32_t copy_count = 0;
            static int64_t total_copy_time_ms = 0;
            copy_count++;
            total_copy_time_ms += copy_time_ms;
            if (copy_count % 100 == 0 && copy_time_ms > 5) {
                int64_t avg_copy_time = total_copy_time_ms / copy_count;
                ESP_LOGI(TAG, "Copy performance: avg=%lld ms, last=%lld ms", avg_copy_time, copy_time_ms);
            }

        }

        // 切换缓冲区标志（数据已经写入target_fb）
        // 注意：对于 MIPI DSI 帧缓冲区模式，数据写入帧缓冲区后，MIPI 控制器会自动显示。
        // 帧率由 AVI 播放器的帧间隔控制，不需要等待 VSYNC 回调。
    }

    // 检查处理时间，如果超过40ms（25fps的帧间隔），记录警告
    int64_t frame_process_time_us = esp_timer_get_time() - frame_start_time;
    int64_t frame_process_time_ms = frame_process_time_us / 1000;
    total_process_time_us += frame_process_time_us;
    
    // 实际FPS统计
    static int64_t fps_last_time_us = 0;
    static uint32_t fps_frame_count = 0;
    static int64_t max_process_time_ms = 0;
    static int64_t min_process_time_ms = 9999;
    
    if (fps_last_time_us == 0) {
        fps_last_time_us = frame_start_time;
    }
    
    fps_frame_count++;
    if (frame_process_time_ms > max_process_time_ms) {
        max_process_time_ms = frame_process_time_ms;
    }
    if (frame_process_time_ms < min_process_time_ms) {
        min_process_time_ms = frame_process_time_ms;
    }
    
    // 每100帧输出一次性能统计
    if (frame_process_count % 100 == 0) {
        int64_t avg_time_ms = (total_process_time_us / frame_process_count) / 1000;
        int64_t elapsed_time_us = esp_timer_get_time() - fps_last_time_us;
        int64_t elapsed_time_ms = elapsed_time_us / 1000;
        float actual_fps = (fps_frame_count * 1000.0f) / elapsed_time_ms;
        
        // ESP_LOGI(TAG, "Performance: processed=%u, skipped=%u, avg_time=%lld ms (min=%lld, max=%lld), skip_rate=%.1f%%, actual_fps=%.1f",
        //          frame_process_count, frame_skip_count, avg_time_ms, min_process_time_ms, max_process_time_ms,
        //          frame_process_count > 0 ? frame_skip_count * 100.0f / (frame_process_count + frame_skip_count) : 0,
        //          actual_fps);
        
        // 重置统计
        fps_last_time_us = esp_timer_get_time();
        fps_frame_count = 0;
        max_process_time_ms = 0;
        min_process_time_ms = 9999;
    }
    
    // 如果处理时间超过阈值，记录警告
    if (frame_process_time_ms > 40) {
        // ESP_LOGW(TAG, "Frame processing too slow: %lld ms (target: 40ms for 25fps)", frame_process_time_ms);
    }
    
    // 更新上一帧处理时间和结束时间
    // 注意：不要设置过大的值，避免导致所有帧都被跳过
    last_frame_process_time_ms = frame_process_time_ms;
    last_frame_end_time_us = esp_timer_get_time();

    xSemaphoreGive(video_mutex);
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器音频帧回调函数
 * @param       data 音频帧数据
 * @param       arg 用户上下文
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器音频帧回调函数 将 PCM 音频数据通过 I2S 输出
—————————————————————————————————————————————————————————————————————————————————*/
static void audio_frame_callback(frame_data_t *data, void *arg)
{
    if (!data || data->type != FRAME_TYPE_AUDIO) {
        return;
}

    // 检查数据是否有效
    if (!data->data || data->data_bytes == 0) {
        ESP_LOGD(TAG, "Empty audio frame, skipping");
        return;
    }

    // 检查音频格式
    if (data->audio_info.format != FORMAT_PCM) {
        ESP_LOGW(TAG, "Unsupported audio format: %d (expected FORMAT_PCM=0)", data->audio_info.format);
        return;
    }
    
    // 使用 I2S 驱动写入音频数据
    // 优化：使用更长的超时时间，确保音频数据能够写入
    // 即使视频处理慢，也要保证音频流畅
    audio_write_count++;
    int64_t audio_start = esp_timer_get_time();
    size_t bytes_written = 0;
    // 增加超时时间到500ms，确保音频数据能够写入，避免卡顿
    esp_err_t ret = Codec_Driver_I2S_Write(data->data, data->data_bytes, &bytes_written, 500);
    int64_t audio_write_time = (esp_timer_get_time() - audio_start) / 1000; // ms
    
    if (ret != ESP_OK) {
        if (ret == ESP_ERR_TIMEOUT) {
            audio_timeout_count++;
            // 缓冲区满，尝试分块写入，避免完全丢失音频数据
            if (audio_timeout_count % 50 == 0) {  // 每50次超时记录一次
                ESP_LOGW(TAG, "I2S buffer full (count=%u), wrote %zu/%zu bytes", 
                         audio_timeout_count, bytes_written, data->data_bytes);
            }
            // 如果部分写入，继续尝试写入剩余数据
            if (bytes_written > 0 && bytes_written < data->data_bytes) {
                size_t remaining = data->data_bytes - bytes_written;
                size_t chunk_size = remaining / 4;  // 分4块写入
                size_t offset = bytes_written;
                for (int i = 0; i < 4 && offset < data->data_bytes; i++) {
                    size_t to_write = (offset + chunk_size <= data->data_bytes) ? chunk_size : (data->data_bytes - offset);
                    esp_err_t ret2 = esp_codec_dev_write(Codec_Driver_Get_Handle(), data->data , to_write);
                    offset += to_write;
                }
                if (offset < data->data_bytes) {
                    audio_lost_bytes += (data->data_bytes - offset);
                }
            } else if (bytes_written == 0) {
                // 完全无法写入，记录丢失的字节数
                audio_lost_bytes += data->data_bytes;
            }
        } else {
            ESP_LOGW(TAG, "Failed to write audio data: %s", esp_err_to_name(ret));
        }
    } else if (bytes_written < data->data_bytes) {
        // 部分写入，尝试写入剩余数据
        size_t remaining = data->data_bytes - bytes_written;
        size_t additional_written = 0;
        // 增加超时时间，确保剩余数据能够写入
        Codec_Driver_I2S_Write(data->data + bytes_written, remaining, &additional_written, 300);
        if (additional_written < remaining) {
            audio_lost_bytes += (remaining - additional_written);
        }
    }
    
    // // 每200次音频写入输出一次统计
    // if (audio_write_count % 200 == 0) {
    //     float timeout_rate = (audio_timeout_count * 100.0f) / audio_write_count;
    //     ESP_LOGI(TAG, "Auites=%u, timeouts=%u (%.1f%%), lost_bytes=%u", 
    //              audio_write_count, auddio stats: wrio_timeout_count, timeout_rate, audio_lost_bytes);
    // }
    
    // // 如果写入时间过长，记录警告
    // if (audio_write_time > 50) {
    //     ESP_LOGW(TAG, "Audio write took %lld ms (too slow)", audio_write_time);
    // }
}

/**
 * @brief 音频时钟设置回调函数
 */
static void audio_set_clock_callback(uint32_t rate, uint32_t bits_cfg, uint32_t ch, void *arg)
{
    ESP_LOGI(TAG, "Audio set clock: rate %"PRIu32", bits %"PRIu32", channels %"PRIu32, rate, bits_cfg, ch);
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器播放结束回调函数
 * @param       arg 用户上下文
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器播放结束回调函数 如果启用了循环播放，会自动重新开始播放
—————————————————————————————————————————————————————————————————————————————————*/
static void avi_play_end_callback(void *arg)
{
    ESP_LOGI(TAG, "AVI play end");
    is_playing = false;
    
    // 如果启用了循环播放，重新开始播放
    if (loop_enabled && current_filename) {
        ESP_LOGI(TAG, "Loop enabled, restarting playback...");
        vTaskDelay(pdMS_TO_TICKS(100)); // 短暂延迟，确保资源释放
        esp_err_t ret = avi_player_play_from_file(avi_handle, current_filename);
        if (ret == ESP_OK) {
            is_playing = true;
            ESP_LOGI(TAG, "Restarted playback: %s", current_filename);
        } else {
            ESP_LOGE(TAG, "Failed to restart playback: %s", esp_err_to_name(ret));
            loop_enabled = false; // 如果重启失败，禁用循环
        }
    }
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器初始化
 * @param       i2s_config I2S 配置
 * @param       codec_config CODEC 配置
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 AVI 播放器初始化
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AVI_Player_Init(Codec_Driver_Config_t codec_config)
{
    esp_err_t ret = ESP_OK;
    ret = TFT_AUDIO_Player_Initial(codec_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize TFT PCM Player");
        return ret;
    }
    ESP_LOGI(TAG, "TFT PCM Player initialized successfully");
    // 初始化视频解码器
    ret = video_decoder_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize video decoder");
        TFT_AUDIO_Player_Deinitial();
        return ret;
    }
    ESP_LOGI(TAG, "Video decoder initialized successfully");
    // 配置 AVI 播放器
    avi_player_config_t config = {
        .buffer_size = 240 * 1024,                    // 60KB 缓冲区
        .video_cb = video_frame_callback,            // 视频帧回调
        .audio_cb = audio_frame_callback,            // 音频帧回调
        .audio_set_clock_cb = audio_set_clock_callback, // 音频时钟设置回调
        .avi_play_end_cb = avi_play_end_callback,    // 播放结束回调
        .priority = 5,                               // 任务优先级
        .coreID = 1,                                 // 运行在核心 1
        .user_data = NULL,                           // 用户数据
        .stack_size = 8192,                          // 栈大小
        .stack_in_psram = false,                     // 从 flash 读取，不使用 PSRAM
    };

    ret = avi_player_init(config, &avi_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize AVI player: %s", esp_err_to_name(ret));
        video_decoder_deinit();
        Codec_Driver_Deinit();
        return ret;
    }

    ESP_LOGI(TAG, "TFT Player initialized successfully");
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器反初始化
 * @param       NA
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器反初始化
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_AVI_Player_Deinit(void)
{
    if (avi_handle) {
        avi_player_play_stop(avi_handle);
        avi_player_deinit(avi_handle);
        avi_handle = NULL;
    }
    loop_enabled = false;
    if (current_filename) {
        free(current_filename);
        current_filename = NULL;
    }
    
    video_decoder_deinit();
    Codec_Driver_Deinit();
    
    // 输出最终性能统计
    if (frame_process_count > 0) {
        int64_t avg_time_ms = (total_process_time_us / frame_process_count) / 1000;
        ESP_LOGI(TAG, "Final video stats: processed=%u, skipped=%u, avg_time=%lld ms",
                 frame_process_count, frame_skip_count, avg_time_ms);
    }
    
    if (audio_write_count > 0) {
        float timeout_rate = (audio_timeout_count * 100.0f) / audio_write_count;
        ESP_LOGI(TAG, "Final audio stats: writes=%u, timeouts=%u (%.1f%%), lost_bytes=%u",
                 audio_write_count, audio_timeout_count, timeout_rate, audio_lost_bytes);
    }
    
    // 重置统计
    frame_process_count = 0;
    frame_skip_count = 0;
    total_process_time_us = 0;
    audio_write_count = 0;
    audio_timeout_count = 0;
    audio_lost_bytes = 0;
    
    ESP_LOGI(TAG, "TFT Player deinitialized");
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器播放
 * @param       filename AVI 文件路径
 * @param       loop 是否循环播放
 * @param       angle 旋转角度：0, 90, 180, 270 (不要旋转,很卡.生成avi文件的时候直接生成旋转的文件)
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 AVI 播放器播放
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AVI_Player_Play(const char *filename, bool loop)
{
    if (!avi_handle) {
        ESP_LOGE(TAG, "TFT Player not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (!filename) {
        ESP_LOGE(TAG, "Invalid filename");
        return ESP_ERR_INVALID_ARG;
    }



    // 保存文件名、循环标志和旋转角度
    if (current_filename) {
        free(current_filename);
        current_filename = NULL;
    }
    size_t len = strlen(filename) + 1;
    current_filename = (char *)malloc(len);
    if (current_filename) {
        strcpy(current_filename, filename);
    }

    Log_For_Size = false;

    // 重置性能统计
    frame_process_count = 0;
    frame_skip_count = 0;
    total_process_time_us = 0;
    audio_write_count = 0;
    audio_timeout_count = 0;
    audio_lost_bytes = 0;

    is_playing = true;
    loop_enabled = loop;
    esp_err_t ret = avi_player_play_from_file(avi_handle, filename);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to play AVI file: %s", esp_err_to_name(ret));
        is_playing = false;
        loop_enabled = false;
        if (current_filename) {
            free(current_filename);
            current_filename = NULL;
        }
        return ret;
    }

    ESP_LOGI(TAG, "Playing AVI file: %s (loop: %s)", filename, loop ? "enabled" : "disabled");
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器停止播放
 * @param       NA
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器停止播放
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_AVI_Player_Stop(void)
{
    if (avi_handle) {
        avi_player_play_stop(avi_handle);
        is_playing = false;
        loop_enabled = false; // 停止时禁用循环

    }
    if (current_filename) {
        free(current_filename);
        current_filename = NULL;
    }
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器获取播放状态
 * @param       NA
 * @return      true 正在播放
 * @return      false 未播放
 * @exception   NA
 * @property    核心组件 AVI 播放器获取播放状态
—————————————————————————————————————————————————————————————————————————————————*/
bool TFT_AVI_Player_Is_Playing(void)
{
    return is_playing;
}