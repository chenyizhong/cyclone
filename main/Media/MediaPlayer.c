/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP Media_Player相关便捷使用函数
 * @author XiaHui（音频播放），StoneTang（UI里使用）
 * @date 2025-12-10
 * @version N/A
 * @property ：音频播放初始化与控制封装
—————————————————————————————————————————————————————————————————————————————————*/
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "MediaPlayer.h"
#include "esp_log.h"
#include "TFT_Audio_Player.h"
#include "TFT_AVI_Player.h"
#include "GUI.h"
#include "TFT_LCD_HAL.h"
#include "TFT_LCD_JPEG.h"
static const char *TAG = "MediaPlayer";

static bool s_media_inited = false;
extern esp_lcd_panel_handle_t g_panel_handle;
extern int k_lcd_h_res;
extern int k_lcd_v_res;
esp_err_t Media_Player_Init(void)
{
    esp_err_t ret = ESP_OK;
    // // 初始化 JPEG 解码器 AVI 有用到它的句柄
    // esp_err_t ret = TFT_LCD_JPEG_Initial(false);
    // if (ret != ESP_OK) {
    //     ESP_LOGE(TAG, "JPEG init failed: %s", esp_err_to_name(ret));
    //     return ret;
    // }
    // TFT_LCD_JPEG_Set_Panel_Handle(g_panel_handle,
    //                               (size_t)k_lcd_h_res * k_lcd_v_res * 2,
    //                               false,
    //                               k_lcd_h_res,
    //                               k_lcd_v_res);
    // 初始化音频播放组件（I2S + ES8389）
    if (s_media_inited)
    {                  // 已初始化则直接返回
        return ESP_OK; // 返回成功
    }

    // cyclone
    Audio_Codec_Config_t audio_codec_config = {
        .sample_rate = 16000,
        .bits_per_sample = EXAMPLE_BITS_PER_SAMPLE,
        .mclk_multiple = EXAMPLE_MCLK_MULTIPLE,
        .channel_num = 1,
        .i2c_num = I2C_NUM_0,
        .i2c_sda_io = GPIO_NUM_22,
        .i2c_scl_io = GPIO_NUM_23,
        .codec_type = AUDIO_CODEC_TYPE_ES8389,
    };
    Headphone_Amplifier_Config_t headphone_amplifier_config = {
        .volume_max = 63,
        .i2c_num = I2C_NUM_1,
        .i2c_sda_io = GPIO_NUM_9,
        .i2c_scl_io = GPIO_NUM_8,
        .i2c_addr = 0x60,
    };
    Codec_Output_Dev_I2S_Config_t i2s_config = {
        .i2s_mck_io = -1,
        .i2s_bck_io = GPIO_NUM_19, // sclk
        .i2s_ws_io = GPIO_NUM_17,  // LRCK
        .i2s_do_io = GPIO_NUM_16,  // dsdin
        .i2s_di_io = GPIO_NUM_18,  // asdout
        .i2s_num = I2S_NUM_0,
    };

    Codec_Driver_Config_t codec_config = {
        .Audio_Codec_Config = &audio_codec_config,
        .Headphone_Amplifier_Config = &headphone_amplifier_config, // 不使用耳机放大器
        .Codec_Output_Dev_I2S_Config = &i2s_config,
    };
    // ret = TFT_AUDIO_Player_Initial(codec_config);
    // if (ret != ESP_OK)
    // {
    //     ESP_LOGE(TAG, "Failed to initialize audio player");
    //     return ret;
    // }
    ret = TFT_AVI_Player_Init(codec_config);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to initialize video player");
        return ret;
    }
    TFT_Audio_Play_Volume_Level_Set(PCM_VOLUME_HIGH, PCM_VOLUME_MIDDLE);
    ESP_LOGI(TAG, "Media audio initialized"); // 打印初始化成功日志
    ESP_LOGI(TAG, "Media video initialized"); // 打印初始化成功日志
    s_media_inited = true;
    return ESP_OK;                             // 返回成功
}

esp_err_t Media_Player_PlayAudio(const char *path_fmt, Audio_PCM_e audio_id)
{
    if (!s_media_inited) {
        esp_err_t ret = ESP_FAIL;//Media_Player_Init();
        if (ret != ESP_OK) {
            return ret;
        }
    }

    if (!path_fmt) {
        return ESP_ERR_INVALID_ARG;
    }

    return TFT_AUDIO_Player_Play_From_File(path_fmt, audio_id, false);
}

esp_err_t Media_Player_PlayVideo(const char *path, bool loop)
{
    if (!g_panel_handle) {
        ESP_LOGE(TAG, "Panel not initialized, cannot play video");
        return ESP_ERR_INVALID_STATE;
    }

    if (!path) {
        return ESP_ERR_INVALID_ARG;
    }

    return TFT_AVI_Player_Play(path, loop);
}
