#ifndef _HEADPHONE_AMPLIFIER_DRIVER_H_
#define _HEADPHONE_AMPLIFIER_DRIVER_H_
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"

typedef struct {
    uint8_t volume_max;        // 最大音量  默认63,方便将UI音量映射到放大器音量
    i2c_port_t i2c_num;        // I2C 端口
    gpio_num_t i2c_sda_io;     // I2C SDA 引脚
    gpio_num_t i2c_scl_io;     // I2C SCL 引脚
    uint8_t i2c_addr;              // I2C 地址
} Headphone_Amplifier_Config_t; // 耳机放大器配置
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       初始化  音频放大器
 * @param       config 配置参数
 * @param       Channel_Num 声道数
 * @return      esp_err_t ESP_OK 表示成功
 * @exception   NA
 * @property    初始化  音频放大器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_init(const Headphone_Amplifier_Config_t *config,uint8_t Channel_Num);

/**
 * @brief       反初始化  音频放大器
 * @param       NA
 * @return      esp_err_t ESP_OK 表示成功
 * @exception   NA
 * @property    反初始化  音频放大器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_deinit(void);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       使能/禁用  音频放大器
 * 
 * @param       enable true 使能, false 禁用
 * @return      esp_err_t ESP_OK 表示成功
 * @exception   NA
 * @property    使能/禁用  音频放大器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_set_enable(bool enable);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 设置音量
 * 
 * @param volume 音量 (0-100)
 * @return esp_err_t ESP_OK 表示成功
 * @exception   NA
 * @property    设置音量
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_set_volume(uint8_t volume);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       设置耳机放大器静音
 * @param       mute 静音状态
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    设置耳机放大器静音
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_set_Mute(bool mute);

#endif

