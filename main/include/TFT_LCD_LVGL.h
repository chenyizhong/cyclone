#ifndef TFT_LCD_LVGL_H
#define TFT_LCD_LVGL_H

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

extern lv_display_t *TFT_LCD_LVGL_Disp;

bool TFT_LCD_LVGL_Lock(int timeout_ms);
void TFT_LCD_LVGL_Unlock(void);
void TFT_LCD_LVGL_Pause_Flush(void);
void TFT_LCD_LVGL_Resume_Flush(void);

#ifdef __cplusplus
}
#endif

#endif
