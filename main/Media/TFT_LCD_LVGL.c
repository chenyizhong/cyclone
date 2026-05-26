#include "TFT_LCD_LVGL.h"

#include "esp_lv_adapter.h"
#include "freertos/FreeRTOS.h"

extern lv_display_t *g_lvgl_display;

lv_display_t *TFT_LCD_LVGL_Disp = NULL;

static void tft_lvgl_sync_display(void)
{
    if (!TFT_LCD_LVGL_Disp && g_lvgl_display) {
        TFT_LCD_LVGL_Disp = g_lvgl_display;
    }
}

bool TFT_LCD_LVGL_Lock(int timeout_ms)
{
    tft_lvgl_sync_display();
    TickType_t ticks = (timeout_ms < 0) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return esp_lv_adapter_lock(ticks) == ESP_OK;
}

void TFT_LCD_LVGL_Unlock(void)
{
    esp_lv_adapter_unlock();
}

void TFT_LCD_LVGL_Pause_Flush(void)
{
    tft_lvgl_sync_display();
    if (TFT_LCD_LVGL_Disp) {
        // esp_lv_adapter_set_dummy_draw(TFT_LCD_LVGL_Disp, true);
    }
}

void TFT_LCD_LVGL_Resume_Flush(void)
{
    tft_lvgl_sync_display();
    if (TFT_LCD_LVGL_Disp) {
        // esp_lv_adapter_set_dummy_draw(TFT_LCD_LVGL_Disp, false);
    }
}
