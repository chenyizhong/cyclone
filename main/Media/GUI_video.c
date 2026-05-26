#include "GUI.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_lcd_panel_ops.h"
#include "TFT_LCD_JPEG.h"
#include "TFT_LCD_LVGL.h"
#include "sdcardDrv.h"

extern esp_lcd_panel_handle_t g_panel_handle;

static const char *TAG = "GUI_Video";

extern const int k_lcd_h_res;
extern const int k_lcd_v_res;

esp_err_t GUI_Play_Video(const char *file_name, bool loop_play, const int target_fps)
{
    bool use_rgb888 = true;  // 是否使用RGB888
    if (!file_name) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!g_panel_handle) {
        ESP_LOGE(TAG, "Panel handle not ready");
        return ESP_ERR_INVALID_STATE;
    }
    if (!sdcard_is_mounted()) {
        ESP_LOGE(TAG, "SD card not mounted");
        return ESP_ERR_INVALID_STATE;
    }

    static bool s_jpeg_inited = false;
    if (!s_jpeg_inited) {
        esp_err_t ret = TFT_LCD_JPEG_Initial(use_rgb888);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "JPEG init failed: %s", esp_err_to_name(ret));
            return ret;
        }
        TFT_LCD_JPEG_Set_Panel_Handle(g_panel_handle,
                                      (size_t)k_lcd_h_res * k_lcd_v_res * (use_rgb888 ? 3 : 2),
                                      false,
                                      k_lcd_h_res,
                                      k_lcd_v_res);
        s_jpeg_inited = true;
    }

    TFT_LCD_LVGL_Pause_Flush();

    int play_times = loop_play ? -1 : 1;
    esp_err_t ret = TFT_LCD_JPEG_Start_Frames_Playback(file_name, play_times, target_fps);
    if (ret != ESP_OK) {
        TFT_LCD_LVGL_Resume_Flush();
        ESP_LOGE(TAG, "Failed to play MJPEG: %s", file_name);
        return ret;
    }

    ESP_LOGI(TAG, "Playing MJPEG: %s", file_name);
    return ESP_OK;
}
