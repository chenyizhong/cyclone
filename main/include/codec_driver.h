#ifndef _CODEC_DRIVER_H_
#define _CODEC_DRIVER_H_

#include "esp_err.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "headphone_amplifier_driver.h"
typedef enum {
    AUDIO_CODEC_TYPE_ES8311,
    AUDIO_CODEC_TYPE_ES8389,
    AUDIO_CODEC_TYPE_MAX,
} audio_codec_type_t;

typedef struct {
    uint32_t sample_rate;      // 采样率
    uint8_t bits_per_sample;    // 每采样位数
    uint32_t mclk_multiple;    // MCLK 倍数
    uint8_t channel_num;        // 声道数
    i2c_port_t i2c_num;        // I2C 端口
    gpio_num_t i2c_sda_io;     // I2C SDA 引脚
    gpio_num_t i2c_scl_io;     // I2C SCL 引脚
    audio_codec_type_t codec_type; // CODEC 类型
} Audio_Codec_Config_t; // CODEC 配置

 typedef struct {
    gpio_num_t i2s_mck_io;     // MCK 引脚
    gpio_num_t i2s_bck_io;     // BCK 引脚
    gpio_num_t i2s_ws_io;      // WS 引脚
    gpio_num_t i2s_do_io;      // DO 引脚
    gpio_num_t i2s_di_io;      // DI 引脚
    i2s_port_t i2s_num;        // I2S 端口
} Codec_Output_Dev_I2S_Config_t; // CODEC 输出 I2S 配置

/**
 * @brief CODEC 编解码器配置结构
 */
typedef struct {
    Audio_Codec_Config_t *Audio_Codec_Config;
    Headphone_Amplifier_Config_t *Headphone_Amplifier_Config;
    Codec_Output_Dev_I2S_Config_t *Codec_Output_Dev_I2S_Config;
} Codec_Driver_Config_t; // CODEC 编解码器配置

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 初始化 CODEC 编解码器
 * 
 * @param config CODEC 配置参数（可以为 NULL，使用默认配置）
 * @return esp_err_t 
 * @exception NA
 * @property 初始化 CODEC 编解码器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Init(const Codec_Driver_Config_t *config);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 反初始化 CODEC 编解码器
 * 
 * @return esp_err_t 
 * @exception NA
 * @property 反初始化 CODEC 编解码器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Deinit(void);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 设置音量
 * 
 * @param basic_volume 音量值 (0-100)
 * @param Headphone_volume 耳机音量值 (0-100)
 * @return esp_err_t 
 * @exception NA
 * @property 设置音量
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Set_Volume(uint8_t basic_volume, uint8_t Headphone_volume);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 设置静音
 * 
 * @param mute 静音状态
 * @return esp_err_t 
 * @exception NA
 * @property 设置静音
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Set_Mute(bool mute);


/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 获取 CODEC 设备句柄
 * 
 * @return esp_codec_dev_handle_t 
 * @exception NA
 * @property ： 获取 CODEC 设备句柄
—————————————————————————————————————————————————————————————————————————————————*/
esp_codec_dev_handle_t Codec_Driver_Get_Handle(void);

/**——————————————————————————————————————————————————————————————————————————————
 * @brief       写入音频数据到 I2S
 * @param       data 音频数据
 * @param       data_len 数据长度
 * @param       bytes_written 实际写入的字节数
 * @param       timeout_ms 超时时间（毫秒）
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    写入音频数据到 I2S
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_I2S_Write(const uint8_t *data, size_t data_len, size_t *bytes_written, uint32_t timeout_ms);


#endif // _CODEC_DRIVER_H_

