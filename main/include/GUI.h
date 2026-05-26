#ifndef GUI_H
#define GUI_H

#include <stdbool.h>

#include "esp_err.h"

esp_err_t GUI_LCD_Initial(void);
esp_err_t GUI_LVGL_Initial(void);
void GUI_TFT_LCD_SetErP_OnOff(bool state);
esp_err_t GUI_Play_Video(const char *file_name, bool loop_play, const int target_fps);


#endif
