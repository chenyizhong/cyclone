#include "codec_driver.h"
#include "esp_log.h"
#include "esp_check.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_codec_dev_vol.h"
#include "headphone_amplifier_driver.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "esp_idf_version.h"
#include "esp_err.h"
#include "esp_codec_dev.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static const char *TAG = "codec_driver";

static esp_codec_dev_handle_t Codec_Output_Dev_Handle = NULL;// codec device handle
static const audio_codec_ctrl_if_t *Codec_Output_Dev_Ctrl_If = NULL;// codec control interface
static const audio_codec_data_if_t *Codec_Output_Dev_Data_If = NULL;// codec data interface
static const audio_codec_if_t *Codec_Output_Dev_Codec_If = NULL;// codec interface
static i2s_chan_handle_t Codec_Output_Dev_I2S_TX_Handle = NULL;// i2s tx handle
static i2s_chan_handle_t Codec_Output_Dev_I2S_RX_Handle = NULL;// i2s rx handle

static Audio_Codec_Config_t *Audio_Codec_Config = NULL;// codec config
static Headphone_Amplifier_Config_t *Headphone_Amplifier_Config = NULL;// headphone amplifier config
static Codec_Output_Dev_I2S_Config_t *Codec_Output_Dev_I2S_Config = NULL;// codec output dev i2s config
static SemaphoreHandle_t Codec_Output_Dev_I2S_TX_Mutex = NULL;// i2s tx mutex
static i2c_master_bus_handle_t i2c_bus_handle = NULL;// i2c master bus handle
/**——————————————————————————————————————————————————————————————————————————————
 * @brief       初始化 CODEC 编解码器
 * @param       config CODEC 配置参数
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    初始化 CODEC 编解码器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Init(const Codec_Driver_Config_t *config)
{
    if(config == NULL)
    {
        ESP_LOGE(TAG, "Codec driver config is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    ESP_LOGI(TAG, "Codec driver initializing");
    Audio_Codec_Config = config->Audio_Codec_Config;
    Headphone_Amplifier_Config = config->Headphone_Amplifier_Config;
    Codec_Output_Dev_I2S_Config = config->Codec_Output_Dev_I2S_Config;
    // 检查配置是否有效
    Audio_Codec_Config->channel_num = Audio_Codec_Config->channel_num ?Audio_Codec_Config->channel_num:1;
    Audio_Codec_Config->sample_rate = Audio_Codec_Config->sample_rate ?Audio_Codec_Config->sample_rate:16000;
    Audio_Codec_Config->mclk_multiple = Audio_Codec_Config->mclk_multiple ?Audio_Codec_Config->mclk_multiple:256;
    /* Initialize I2C peripheral */
    i2c_master_bus_config_t i2c_bus_cfg = {
        .i2c_port = Audio_Codec_Config->i2c_num,
        .sda_io_num = Audio_Codec_Config->i2c_sda_io,
        .scl_io_num = Audio_Codec_Config->i2c_scl_io,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags = {
            .enable_internal_pullup = true,
        },
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_handle), TAG, "Codec driver create i2c master bus failed");


    // /* 创建 GPIO 接口 */
    // const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    // ESP_RETURN_ON_FALSE(gpio_if != NULL, ESP_FAIL, TAG, "create gpio interface failed");

    if(Audio_Codec_Config->codec_type == AUDIO_CODEC_TYPE_ES8389)
    {    
        /* 创建 I2C 控制接口 */
        audio_codec_i2c_cfg_t i2c_cfg = {
            .port = Audio_Codec_Config->i2c_num,
            .addr = ES8389_CODEC_DEFAULT_ADDR,
            .bus_handle = i2c_bus_handle,  // 传递 I2C 总线句柄
        };
        Codec_Output_Dev_Ctrl_If = audio_codec_new_i2c_ctrl(&i2c_cfg);
        ESP_RETURN_ON_FALSE(Codec_Output_Dev_Ctrl_If != NULL, ESP_FAIL, TAG, "Codec driver create i2c ctrl interface failed");

        /* 创建 CODEC codec 接口 */
        es8389_codec_cfg_t es8389_cfg = {
            .ctrl_if = Codec_Output_Dev_Ctrl_If,
            .gpio_if = NULL,
            .codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH,
            .pa_pin = -1,  // 如果不需要 PA 控制，设置为 -1
            .use_mclk = false,
            .master_mode = false,
            .digital_mic = false,
            .invert_mclk = false,
            .invert_sclk = false,
            .hw_gain = {
                .pa_voltage = 5.0f,      // PA 电压，典型值 5.0V
                .codec_dac_voltage = 3.3f,  // Codec DAC 电压，典型值 3.3V
                .pa_gain = 0.0f,         // PA 增益（分贝），根据硬件电路设置
            },
        };
        Codec_Output_Dev_Codec_If = es8389_codec_new(&es8389_cfg);
    }
    else if(Audio_Codec_Config->codec_type == AUDIO_CODEC_TYPE_ES8311)
    {
        /* 创建 I2C 控制接口 */
        audio_codec_i2c_cfg_t i2c_cfg = {
            .port = Audio_Codec_Config->i2c_num,
            .addr = ES8311_CODEC_DEFAULT_ADDR,
            .bus_handle = i2c_bus_handle,  // 传递 I2C 总线句柄
        };
        Codec_Output_Dev_Ctrl_If = audio_codec_new_i2c_ctrl(&i2c_cfg);
        ESP_RETURN_ON_FALSE(Codec_Output_Dev_Ctrl_If != NULL, ESP_FAIL, TAG, "Codec driver create i2c ctrl interface failed");

        es8311_codec_cfg_t es8311_cfg = {
            .ctrl_if = Codec_Output_Dev_Ctrl_If,
            .gpio_if = NULL,
            .codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH,
            .pa_pin = -1,  // 如果不需要 PA 控制，设置为 -1
            .use_mclk = false,
            .master_mode = false,
            .digital_mic = false,
            .invert_mclk = false,
            .invert_sclk = false,
        };
        Codec_Output_Dev_Codec_If = es8311_codec_new(&es8311_cfg);
    }
    else
    {
        ESP_LOGE(TAG, "Codec driver codec type not supported");
        return ESP_ERR_NOT_SUPPORTED;
    }
    ESP_RETURN_ON_FALSE(Codec_Output_Dev_Codec_If != NULL, ESP_FAIL, TAG, "Codec driver create codec codec interface failed");

    // 初始化 I2S 驱动
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(Codec_Output_Dev_I2S_Config->i2s_num, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true; // Auto clear the legacy data in the DMA buffer
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &Codec_Output_Dev_I2S_TX_Handle, &Codec_Output_Dev_I2S_RX_Handle));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(Audio_Codec_Config->sample_rate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = Codec_Output_Dev_I2S_Config->i2s_mck_io,
            .bclk = Codec_Output_Dev_I2S_Config->i2s_bck_io,
            .ws = Codec_Output_Dev_I2S_Config->i2s_ws_io,
            .dout = Codec_Output_Dev_I2S_Config->i2s_do_io,
            .din = Codec_Output_Dev_I2S_Config->i2s_di_io,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    std_cfg.clk_cfg.mclk_multiple = Audio_Codec_Config->mclk_multiple;
    if(Audio_Codec_Config->channel_num == 2)
    {
        std_cfg.slot_cfg.slot_mode = I2S_SLOT_MODE_STEREO;
    }
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(Codec_Output_Dev_I2S_TX_Handle, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(Codec_Output_Dev_I2S_RX_Handle, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(Codec_Output_Dev_I2S_TX_Handle));// always open 
    ESP_ERROR_CHECK(i2s_channel_enable(Codec_Output_Dev_I2S_RX_Handle));
    /* 创建 I2S 数据接口 */
    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = 0,  // 不使用时设置为 0
        .rx_handle = Codec_Output_Dev_I2S_RX_Handle,
        .tx_handle = Codec_Output_Dev_I2S_TX_Handle,
    };
    Codec_Output_Dev_Data_If = audio_codec_new_i2s_data(&i2s_cfg);
    ESP_RETURN_ON_FALSE(Codec_Output_Dev_Data_If != NULL, ESP_FAIL, TAG, "Codec driver create i2s data interface failed");

    // 建立I2S 播放的互斥信号量
    Codec_Output_Dev_I2S_TX_Mutex = xSemaphoreCreateMutex();
    /* 创建 codec 设备 */
    esp_codec_dev_cfg_t dev_cfg = {
        .codec_if = Codec_Output_Dev_Codec_If,
        .data_if = Codec_Output_Dev_Data_If,
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
    };
    Codec_Output_Dev_Handle = esp_codec_dev_new(&dev_cfg);
    ESP_RETURN_ON_FALSE(Codec_Output_Dev_Handle != NULL, ESP_FAIL, TAG, "Codec driver create codec device failed");

    /* 打开 codec 设备并设置采样率 */
    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16,
        .channel = Audio_Codec_Config->channel_num,
        .sample_rate = Audio_Codec_Config->sample_rate,
        .mclk_multiple = Audio_Codec_Config->mclk_multiple,
    };
    int ret = esp_codec_dev_open(Codec_Output_Dev_Handle, &fs);
    ESP_RETURN_ON_FALSE(ret == ESP_CODEC_DEV_OK, ESP_FAIL, TAG, "Codec driver open codec device failed");
    // esp_codec_set_disable_when_closed(Codec_Output_Dev_Handle, false);
    /* 设置音量 */
    ret = esp_codec_dev_set_out_vol(Codec_Output_Dev_Handle, 0);
    ESP_RETURN_ON_FALSE(ret == ESP_CODEC_DEV_OK, ESP_FAIL, TAG, "Codec driver set codec volume failed");
    
    if(Headphone_Amplifier_Config != NULL)
    {
        ret = Headphone_Amplifier_init(Headphone_Amplifier_Config,Audio_Codec_Config->channel_num);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Codec driver Audio will continue without Headphone Amplifier");
            // 不返回错误，允许继续（某些硬件可能没有 Headphone Amplifier）
        } else {
            ESP_LOGI(TAG, "Codec driver Headphone Amplifier initialized successfully");
        }
    }
    ESP_LOGI(TAG, "Codec driver initialized successfully");
    return ESP_OK;
}

/**——————————————————————————————————————————————————————————————————————————————
 * @brief       反初始化 CODEC 编解码器
 * @param       NA
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    反初始化 CODEC 编解码器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Deinit(void)
{
    if(Headphone_Amplifier_Config != NULL)
    {
        Headphone_Amplifier_deinit();
    }
    
    if (Codec_Output_Dev_Handle) {
        esp_codec_dev_close(Codec_Output_Dev_Handle);
        esp_codec_dev_delete(Codec_Output_Dev_Handle);
        Codec_Output_Dev_Handle = NULL;
    }
    
    // 先关闭 codec 控制接口，这会移除 I2C 设备
    if (Codec_Output_Dev_Ctrl_If) {
        Codec_Output_Dev_Ctrl_If->close(Codec_Output_Dev_Ctrl_If);
        Codec_Output_Dev_Ctrl_If = NULL;
    }
    
    Codec_Output_Dev_Codec_If = NULL;
    Codec_Output_Dev_Data_If = NULL;
    
    // 在移除所有设备后，才能删除 I2C 总线
    if (i2c_bus_handle != NULL) {
        i2c_del_master_bus(i2c_bus_handle);
        i2c_bus_handle = NULL;
    }
    

    if (Codec_Output_Dev_I2S_TX_Handle) {
        i2s_channel_disable(Codec_Output_Dev_I2S_TX_Handle);
    }
    if (Codec_Output_Dev_I2S_RX_Handle) {
        i2s_channel_disable(Codec_Output_Dev_I2S_RX_Handle);
    }
    // Give pending DMA/interrupts time to drain before deleting channels.
    vTaskDelay(pdMS_TO_TICKS(20));
    if (Codec_Output_Dev_I2S_TX_Handle) {
        i2s_del_channel(Codec_Output_Dev_I2S_TX_Handle);
        Codec_Output_Dev_I2S_TX_Handle = NULL;
    }
    if (Codec_Output_Dev_I2S_RX_Handle) {
        i2s_del_channel(Codec_Output_Dev_I2S_RX_Handle);
        Codec_Output_Dev_I2S_RX_Handle = NULL;
    }
    if(Codec_Output_Dev_I2S_TX_Mutex != NULL)
    {
        vSemaphoreDelete(Codec_Output_Dev_I2S_TX_Mutex);
        Codec_Output_Dev_I2S_TX_Mutex = NULL;
    }
    ESP_LOGI(TAG, "Codec driver deinitialized");
    return ESP_OK;
}

/**——————————————————————————————————————————————————————————————————————————————
 * @brief       设置音量
 * @param       volume 音量值 (0-100)
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    设置音量
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Set_Volume(uint8_t basic_volume, uint8_t Headphone_volume)
{
    esp_err_t ret = ESP_OK;
    if (!Codec_Output_Dev_Handle) {
        ESP_LOGE(TAG, "Codec driver codec device handle is NULL");
        return ESP_ERR_INVALID_STATE;
    }
    if(basic_volume != 0xFF)
    {
        ret = esp_codec_dev_set_out_vol(Codec_Output_Dev_Handle, basic_volume);
        if (ret != ESP_CODEC_DEV_OK) {
            ESP_LOGE(TAG, "Codec driver set volume failed: %d", ret);
            return ret;
        }
    }
    if(Headphone_volume != 0xFF && Headphone_Amplifier_Config != NULL)
    {
        ret = Headphone_Amplifier_set_volume(Headphone_volume);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Headphone Amplifier set volume failed (may not be present)");
            return ret;
        }
    }
    return ESP_OK;
}
/**——————————————————————————————————————————————————————————————————————————————
 * @brief       设置静音
 * @param       mute 静音状态
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    设置静音
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Codec_Driver_Set_Mute(bool mute)
{
    return Headphone_Amplifier_set_Mute(mute);
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 获取 CODEC 设备句柄
 * 
 * @return esp_codec_dev_handle_t 
 * @exception NA
 * @property ： 获取 CODEC 设备句柄
—————————————————————————————————————————————————————————————————————————————————*/
esp_codec_dev_handle_t Codec_Driver_Get_Handle(void)
{
   return Codec_Output_Dev_Handle;
}
/**——————————————————————————————————————————————————————————————————————————————
 * @brief       获取 I2S TX 通道句柄
 * @param       NA
 * @return      i2s_chan_handle_t 句柄
 * @exception   NA
 * @property    获取 I2S TX 通道句柄
—————————————————————————————————————————————————————————————————————————————————*/
i2s_chan_handle_t I2S_Driver_Get_TX_Handle(void)
{
    return Codec_Output_Dev_I2S_TX_Handle;
}

/**——————————————————————————————————————————————————————————————————————————————
 * @brief       获取 I2S RX 通道句柄
 * @param       NA
 * @return      i2s_chan_handle_t 句柄
 * @exception   NA
 * @property    获取 I2S RX 通道句柄
—————————————————————————————————————————————————————————————————————————————————*/
i2s_chan_handle_t I2S_Driver_Get_RX_Handle(void)
{
    return Codec_Output_Dev_I2S_RX_Handle;
}

/**——————————————————————————————————————————————————————————————————————————————
 * @brief       获取 I2S 端口号
 * @param       NA
 * @return      i2s_port_t 端口号
 * @exception   NA
 * @property    获取 I2S 端口号
—————————————————————————————————————————————————————————————————————————————————*/
i2s_port_t I2S_Driver_Get_I2S_NUM(void)
{
    return Codec_Output_Dev_I2S_Config->i2s_num;
}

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
esp_err_t Codec_Driver_I2S_Write(const uint8_t *data, size_t data_len, size_t *bytes_written, uint32_t timeout_ms)
{
    esp_err_t ret = ESP_OK;
    if (!Codec_Output_Dev_I2S_TX_Handle) {
        ESP_LOGE(TAG, "I2S TX handle is NULL");
        return ESP_ERR_INVALID_STATE;
    }
    if(xSemaphoreTake(Codec_Output_Dev_I2S_TX_Mutex, pdMS_TO_TICKS(timeout_ms)) != pdPASS)
    {
        ESP_LOGE(TAG, "Codec_Driver_I2S_Write take mutex failed");
        return ESP_ERR_TIMEOUT;
    }   
    ret = i2s_channel_write(Codec_Output_Dev_I2S_TX_Handle, data, data_len, bytes_written, pdMS_TO_TICKS(timeout_ms));
    xSemaphoreGive(Codec_Output_Dev_I2S_TX_Mutex);
    return ret;
}
