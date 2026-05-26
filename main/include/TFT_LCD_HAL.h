#ifndef TFT_LCD_HAL_H
#define TFT_LCD_HAL_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_ldo_regulator.h"
#include "esp_lcd_touch.h"

extern esp_lcd_panel_io_handle_t g_panel_io_handle;
extern esp_lcd_panel_handle_t g_panel_handle;
extern esp_lcd_touch_handle_t g_touch_handle;

typedef enum {
    LCD_CHIP_ST7789,
    LCD_CHIP_JD9365,
    LCD_CHIP_GC9A01,
    LCD_CHIP_RM690B0,
    LCD_CHIP_ST7796,
    LCD_CHIP_HX8399,
    LCD_CHIP_LT8911EXB,
} lcd_chip_t;

typedef enum {
    TOUCH_CHIP_CST328,
    TOUCH_CHIP_FT5x06,
    TOUCH_CHIP_FT7311,
    TOUCH_CHIP_TW31xx,
    TOUCH_CHIP_ILI2511,
    TOUCH_CHIP_GT911,
    TOUCH_CHIP_GT1151,
    TOUCH_CHIP_UNKNOWN,
    TOUCH_CHIP_AUTO_DETECT,
} touch_chip_t;

typedef enum {
    HAPTIC_CHIP_DRV2605L,
} hpatic_chip_t;

typedef struct {
    bool Enable;
    gpio_num_t RST_IO;
    gpio_num_t EN_IO;
    gpio_num_t PWM_IO;
    int chan_id;
    int voltage_mv;
    esp_lcd_dsi_bus_config_t bus_config;
    esp_lcd_dsi_bus_handle_t dsi_bus;
    esp_lcd_dbi_io_config_t dbi_config;
} TFT_LCD_HAL_MIPI_Config_t;

typedef struct {
    bool Enable;
    bool quad_mode;
    gpio_num_t MOSI_IO;
    gpio_num_t MISO_IO;
    gpio_num_t SCLK_IO;
    gpio_num_t CS_IO;
    gpio_num_t DC_IO;
    gpio_num_t DATA0;
    gpio_num_t DATA1;
    gpio_num_t DATA2;
    gpio_num_t DATA3;
    uint32_t PIXEL_CLOCK_HZ;
    int CMD_BITS;
    int PARAM_BITS;
    int Max_Transfer_Size;
} TFT_LCD_HAL_SPI_Config_t;

typedef struct {
    bool Enable;
    i2c_port_t Port_Number;
    gpio_num_t SCL_IO;
    gpio_num_t SDA_IO;
    uint32_t FREQ_HZ;
} TFT_LCD_HAL_I2C_Config_t;

typedef struct {
    bool Enable;
    touch_chip_t chip;
    gpio_num_t RST_IO;
    gpio_num_t INT_IO;
    uint16_t H_RES;
    uint16_t V_RES;
    i2c_port_t I2C_Port_Number;
} TFT_LCD_HAL_Touch_Config_t;

typedef struct {
    bool Enable;
    hpatic_chip_t chip;
    i2c_port_t I2C_Port_Number;
} TFT_LCD_HAL_Haptic_Config_t;

typedef struct {
    gpio_num_t IO;
} TFT_LCD_HAL_Backlight_Config_t;

typedef struct {
    lcd_chip_t chip;
    gpio_num_t RST_IO;
    uint16_t H_RES;
    uint16_t V_RES;
    esp_lcd_panel_io_color_trans_done_cb_t cb_color_trans_done;
    void *user_ctx;
} TFT_LCD_HAL_TFT_Config_t;

typedef struct {
    TFT_LCD_HAL_SPI_Config_t SPI_Port;
    TFT_LCD_HAL_I2C_Config_t I2C_Port[2];
    TFT_LCD_HAL_MIPI_Config_t MIPI_Port;
    TFT_LCD_HAL_TFT_Config_t TFT;
    TFT_LCD_HAL_Backlight_Config_t BK_LIGHT;
    TFT_LCD_HAL_Touch_Config_t TOUCH;
    TFT_LCD_HAL_Haptic_Config_t HAPTIC;
} TFT_LCD_HAL_LCD_Config_t;

esp_err_t TFT_LCD_HAL_MIPI_Initial(TFT_LCD_HAL_MIPI_Config_t *config,
                                   esp_lcd_panel_io_handle_t *handle);

#endif
