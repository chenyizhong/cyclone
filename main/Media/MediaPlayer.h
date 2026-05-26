#pragma once

#include "esp_err.h"
#include "driver/gpio.h"
#include "ui.h"
#include "TFT_Audio_Player.h"
/* Example configurations */
#define EXAMPLE_RECV_BUF_SIZE   (2400)
#define EXAMPLE_SAMPLE_RATE     (16000)  // ES8311 支持的采样率: 8000, 16000, 22050, 32000, 44100, 48000
#define EXAMPLE_MCLK_MULTIPLE   (384) // If not using 24-bit data width, 256 should be enough
#define EXAMPLE_MCLK_FREQ_HZ    (EXAMPLE_SAMPLE_RATE * EXAMPLE_MCLK_MULTIPLE)
#define EXAMPLE_VOICE_VOLUME    80
#define EXAMPLE_BITS_PER_SAMPLE 16
#define EXAMPLE_CHANNELS        1
#define EXAMPLE_I2S_NUM         0
#define EXAMPLE_I2C_NUM         0
// === 硬件配置
#define MEDIA_PANEL_H_RES       1080
#define MEDIA_PANEL_V_RES       1920

#define I2S_BCK_IO     GPIO_NUM_19   // IIS-SCLK
#define I2S_WS_IO      GPIO_NUM_17   // IIS-LRCK
#define I2S_DO_IO      GPIO_NUM_15   // IIS-DSDIN  (P4 -> ES8389)
#define I2S_DI_IO      GPIO_NUM_18   // IIS-ASDOUT (ES8389 -> P4)
#define I2C_SCL_IO      GPIO_NUM_23
#define I2C_SDA_IO      GPIO_NUM_22
#define I2S_MCK_IO      GPIO_NUM_NC
// === I2S for ES8389 ===




// ================== 对外 API ===================
#ifdef __cplusplus
extern "C" {
#endif

/** 初始化音频播放（ES8389 + I2S） */
esp_err_t Media_Player_Init(void);

/** 播放 PCM 音频文件（自动检查初始化状态） */
esp_err_t Media_Player_PlayAudio(const char *path_fmt, Audio_PCM_e audio_id);

/** 播放 MJPEG 视频文件（需面板已初始化） */
esp_err_t Media_Player_PlayVideo(const char *path, bool loop);

#ifdef __cplusplus
}
#endif
