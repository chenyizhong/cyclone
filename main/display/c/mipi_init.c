#include <string.h>

#include "TFT_LCD_HAL.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "TFT_LCD_HAL_MIPI";

// MIPI 总线是否已经初始化。
static bool mipi_initialized = false;

// 初始化 MIPI 相关 GPIO（EN/PWM/RST）。
static void TFT_LCD_HAL_MIPI_GPIO_Init(TFT_LCD_HAL_MIPI_Config_t *mipi_config)
{
    esp_err_t ret;

    if (mipi_config->EN_IO != GPIO_NUM_NC) {
        gpio_config_t en_gpio_config = {
            .intr_type = GPIO_INTR_DISABLE,
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << mipi_config->EN_IO),
            .pull_down_en = 0,
            .pull_up_en = 0,
        };

        ret = gpio_config(&en_gpio_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "EN GPIO config failed: %d", ret);
            return;
        }

        ret = gpio_set_level(mipi_config->EN_IO, 1);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "EN GPIO set level failed: %d", ret);
            return;
        }
    }

    if (mipi_config->PWM_IO != GPIO_NUM_NC) {
        gpio_config_t pwm_gpio_config = {
            .intr_type = GPIO_INTR_DISABLE,
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << mipi_config->PWM_IO),
            .pull_down_en = 0,
            .pull_up_en = 0,
        };

        ret = gpio_config(&pwm_gpio_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "PWM GPIO config failed: %d", ret);
            return;
        }

        ret = gpio_set_level(mipi_config->PWM_IO, 1);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "PWM GPIO set level failed: %d", ret);
            return;
        }
    }

    if (mipi_config->RST_IO != GPIO_NUM_NC) {
        gpio_config_t rst_gpio_config = {
            .intr_type = GPIO_INTR_DISABLE,
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = (1ULL << mipi_config->RST_IO),
            .pull_down_en = 0,
            .pull_up_en = 0,
        };

        ret = gpio_config(&rst_gpio_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "RST GPIO config failed: %d", ret);
            return;
        }

        ret = gpio_set_level(mipi_config->RST_IO, 1);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "RST GPIO set level failed: %d", ret);
            return;
        }
    }
}

// 初始化 MIPI DPHY 的 LDO 电源。
static esp_err_t TFT_LCD_HAL_MIPI_PHY_Power_Init(TFT_LCD_HAL_MIPI_Config_t *mipi_config)
{
    static esp_ldo_channel_handle_t phy_pwr_chan = NULL;
    esp_ldo_channel_config_t ldo_cfg = {
        .chan_id = mipi_config->chan_id,
        .voltage_mv = mipi_config->voltage_mv,
    };

    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &phy_pwr_chan),
                        TAG, "Acquire LDO channel for DPHY failed");
    ESP_LOGI(TAG, "MIPI DSI PHY Powered on");

    return ESP_OK;
}

// 初始化 MIPI DSI 总线与 DBI IO 句柄。
esp_err_t TFT_LCD_HAL_MIPI_Initial(TFT_LCD_HAL_MIPI_Config_t *mipi_config,
                                   esp_lcd_panel_io_handle_t *handle)
{
    esp_err_t ret = ESP_OK;

    ESP_LOGI(TAG, "Initialize MIPI bus");

    if (mipi_initialized) {
        ESP_LOGW(TAG, "MIPI bus already initialized");
        return ESP_OK;
    }

    TFT_LCD_HAL_MIPI_GPIO_Init(mipi_config);
    ESP_RETURN_ON_ERROR(TFT_LCD_HAL_MIPI_PHY_Power_Init(mipi_config),
                        TAG, "DSI PHY power failed");

    esp_lcd_dsi_bus_handle_t mipi_dsi_bus = NULL;
    ret = esp_lcd_new_dsi_bus(&mipi_config->bus_config, &mipi_dsi_bus);
    ESP_GOTO_ON_ERROR(ret, err, TAG, "esp_lcd_new_dsi_bus error");

    ret = esp_lcd_new_panel_io_dbi(mipi_dsi_bus, &mipi_config->dbi_config, handle);
    ESP_GOTO_ON_ERROR(ret, err, TAG, "esp_lcd_new_panel_io_dbi error");

    mipi_config->dsi_bus = mipi_dsi_bus;
    mipi_initialized = true;

    return ret;

err:
    return ret;
}
