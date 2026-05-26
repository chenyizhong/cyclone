#include "headphone_amplifier_driver.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "Headphone_Amplifier";


// HEADPHONE_AMPLIFIER 寄存器定义
#define HEADPHONE_AMPLIFIER_REG_CONTROL       0x01  // 控制寄存器
#define HEADPHONE_AMPLIFIER_REG_VOL_CTL       0x02  // 音量控制寄存器 bit[7:6] = 左右声道 mute, bit[5:0] = 左右声道 volume

// 
static Headphone_Amplifier_Config_t *Headphone_Amplifier_Config = NULL;// headphone amplifier config
static i2c_master_bus_handle_t i2c_bus_handle = NULL;// i2c master bus handle
static i2c_master_dev_handle_t i2c_dev_handle = NULL;// i2c device handle
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       耳机放大器 I2C 写寄存器
 * @param       reg 寄存器地址
 * @param       data 数据
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    耳机放大器 I2C 写寄存器
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t Headphone_Amplifier_write_reg(uint8_t reg, uint8_t data)
{
    if (i2c_dev_handle == NULL) {
        ESP_LOGE(TAG, "I2C device handle is NULL");
        return ESP_ERR_INVALID_STATE;
    }
    
    uint8_t write_buf[2] = {reg, data};
    esp_err_t ret = i2c_master_transmit(i2c_dev_handle, write_buf, sizeof(write_buf), pdMS_TO_TICKS(1000));
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Write reg 0x%02X failed: %s", reg, esp_err_to_name(ret));
    }
    return ret;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       耳机放大器 I2C 读寄存器
 * @param       reg 寄存器地址
 * @param       data 读取的数据
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    耳机放大器 I2C 读寄存器
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t Headphone_Amplifier_read_reg(uint8_t reg, uint8_t *data)
{
    if (i2c_dev_handle == NULL) {
        ESP_LOGE(TAG, "I2C device handle is NULL");
        return ESP_ERR_INVALID_STATE;
    }
    
    // 先写入寄存器地址
    esp_err_t ret = i2c_master_transmit(i2c_dev_handle, &reg, 1, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Write reg address 0x%02X failed: %s", reg, esp_err_to_name(ret));
        return ret;
    }
    
    // 然后读取数据
    ret = i2c_master_receive(i2c_dev_handle, data, 1, pdMS_TO_TICKS(1000));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Read reg 0x%02X failed: %s", reg, esp_err_to_name(ret));
    }
    return ret;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       初始化耳机放大器
 * @param       config 耳机放大器配置
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    初始化耳机放大器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_init(const Headphone_Amplifier_Config_t *config,uint8_t Channel_Num)
{
    esp_err_t ret = ESP_OK;
    ESP_RETURN_ON_FALSE(config != NULL, ESP_ERR_INVALID_ARG, TAG, "Headphone_Amplifier config is NULL");
    ESP_RETURN_ON_FALSE(config->i2c_sda_io != GPIO_NUM_NC && config->i2c_scl_io != GPIO_NUM_NC, 
                        ESP_ERR_INVALID_ARG, TAG, "I2C SDA/SCL pins must be specified");
    Headphone_Amplifier_Config = config;    
        
    ESP_LOGI(TAG, "Headphone_Amplifier initializing");
    i2c_master_get_bus_handle (Headphone_Amplifier_Config->i2c_num, &i2c_bus_handle);
    if(i2c_bus_handle == NULL)
    {
        // 配置 I2C 主总线
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = Headphone_Amplifier_Config->i2c_num,
            .sda_io_num = Headphone_Amplifier_Config->i2c_sda_io,
            .scl_io_num = Headphone_Amplifier_Config->i2c_scl_io,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .flags = {
                .enable_internal_pullup = true,
            },
        };
        
        // 尝试创建 I2C 主总线
        ret = i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_handle);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "I2C master bus creation failed: %s (may be already created by other component)", esp_err_to_name(ret));
            // 如果创建失败，可能是已经被其他组件创建了，尝试继续
        } else {
            ESP_LOGI(TAG, "I2C master bus created: SDA=GPIO%d, SCL=GPIO%d", 
                    Headphone_Amplifier_Config->i2c_sda_io, Headphone_Amplifier_Config->i2c_scl_io);
        }
    }
    // 配置 I2C 设备
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = Headphone_Amplifier_Config->i2c_addr,
        .scl_speed_hz = 100000,  // 100kHz
    };
    
    // 添加 I2C 设备到总线
    ret = i2c_master_bus_add_device(i2c_bus_handle, &dev_cfg, &i2c_dev_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add I2C device: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "I2C device added: address=0x%02X", Headphone_Amplifier_Config->i2c_addr);
    
    // 初始化寄存器
    // 控制寄存器：使能，取消静音
    uint8_t control_reg = 0xC0; // stereo headphone mode
    if(Channel_Num == 1)
    {
        control_reg = 0xD0; // dual mono headphone mode
    }
    ret = Headphone_Amplifier_write_reg(HEADPHONE_AMPLIFIER_REG_CONTROL, control_reg); // 使能左右声道
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Write control register failed: %s, chip may not be present or I2C communication failed", esp_err_to_name(ret));
        // 不返回错误，允许继续（某些硬件可能没有 Headphone Amplifier）
        return ret;
    }
    // // 设置音量
    // ret = Headphone_Amplifier_write_reg(HEADPHONE_AMPLIFIER_REG_VOL_CTL, 0x3F);
    // if (ret != ESP_OK) {
    //     ESP_LOGW(TAG, "Write control register failed: %s, chip may not be present or I2C communication failed", esp_err_to_name(ret));
    //     // 不返回错误，允许继续（某些硬件可能没有 Headphone Amplifier）
    //     return ret;
    // }
    // 设置静音
    // ret = Headphone_Amplifier_set_Mute(true);
    // if (ret != ESP_OK) {
    //     ESP_LOGW(TAG, "Set mute failed: %s, chip may not be present or I2C communication failed", esp_err_to_name(ret));
    //     // 不返回错误，允许继续（某些硬件可能没有 Headphone Amplifier）
    //     return ret;
    // }
    ESP_LOGI(TAG, "Headphone Amplifier initialized successfully");
    
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       反初始化耳机放大器
 * @param       NA
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    反初始化耳机放大器
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_deinit(void)
{
    if (Headphone_Amplifier_Config == NULL) {
        return ESP_OK;
    }
    
    // 从总线移除设备
    if (i2c_dev_handle != NULL) {
        i2c_master_bus_rm_device(i2c_dev_handle);
        i2c_dev_handle = NULL;
    }
    
    // 删除 I2C 总线
    if (i2c_bus_handle != NULL) {
        i2c_del_master_bus(i2c_bus_handle);
        i2c_bus_handle = NULL;
    }
    
    ESP_LOGI(TAG, "Headphone_Amplifier deinitialized");
    
    return ESP_OK;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       设置耳机放大器音量
 * @param       volume 音量
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    设置耳机放大器音量
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_set_volume(uint8_t volume)
{
    // 音量映射
    uint8_t volume_max = Headphone_Amplifier_Config->volume_max?Headphone_Amplifier_Config->volume_max:63;
    uint8_t volume_mapped = (volume * volume_max) / 100;
    // 写寄存器
    esp_err_t ret = Headphone_Amplifier_write_reg(HEADPHONE_AMPLIFIER_REG_VOL_CTL, volume_mapped);
    ESP_RETURN_ON_ERROR(ret, TAG, "Set volume failed");
    
    ESP_LOGI(TAG, "Volume set: %d volume_mapped: %d", volume, volume_mapped);
    
    return ESP_OK;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       设置耳机放大器静音
 * @param       mute 静音状态
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    设置耳机放大器静音
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t Headphone_Amplifier_set_Mute(bool mute)
{
    esp_err_t ret = Headphone_Amplifier_write_reg(HEADPHONE_AMPLIFIER_REG_VOL_CTL, mute ? 0xC0 : 0x3F);
    ESP_RETURN_ON_ERROR(ret, TAG, "Set mute failed");
    
    ESP_LOGD(TAG, "Mute set: %d", mute);
    
    return ESP_OK;
}