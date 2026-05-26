#ifndef _TFT_LCD_JPEG_H_
#define _TFT_LCD_JPEG_H_

#include "lvgl.h"
#include "TFT_LCD_LVGL.h"
#include "esp_err.h"
#include "esp_lcd_panel_ops.h"
#include "driver/jpeg_decode.h"

#define MAX_JPEG_SIZE (20 * 1024)
#define MJPEG_BUFFER_SIZE (48 * 1024)
#define TARGET_FPS 24

typedef struct {
    char path[128];
    int play_times;
} video_play_args_t;

typedef struct {
    lv_obj_t *obj;
    lv_img_dsc_t *img_dsc;
    uint8_t *data;
} jpeg_res_handle_t;

esp_err_t TFT_LCD_JPEG_Initial(bool enable_rgb888);
esp_err_t TFT_LCD_JPEG_Del(void);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       從檔案系統載入 JPEG 圖片並顯示至螢幕指定位置
 * @param       path 圖片檔案的路徑
 * @param       x 顯示的起始 X 座標
 * @param       y 顯示的起始 Y 座標
 * @return      NA
 * @exception   檔案不存在、記憶體不足或讀取失敗
 * @property    顯示 JPEG 圖片功能
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_LCD_JPEG_Load_Image_From_FS(const char *path, lv_coord_t x, lv_coord_t y);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       釋放 JPEG 圖片資源
 * @param       path 圖片檔案的路徑
 * @return      NA
 * @exception   NA
 * @property    釋放 JPEG 圖片資源
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_LCD_JPEG_Unload_Image(const char *path);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       顯示 JPEG 畫面（解碼後）到 LVGL 畫面上指定位置
 * @param       jpeg_data JPEG 原始資料指標
 * @param       jpeg_len JPEG 資料長度
 * @param       x 顯示的起始 X 座標
 * @param       y 顯示的起始 Y 座標
 * @return      NA
 * @exception   解碼失敗、記憶體分配失敗
 * @property    JPEG 解碼與顯示流程
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_LCD_LVGL_Display_JPEG_Frame(uint8_t *jpeg_data, size_t jpeg_len, lv_coord_t x, lv_coord_t y);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       從 buffer 中尋找 JPEG 的起始與結束標記 (0xFFD8 ~ 0xFFD9)
 * @param       buffer 輸入的資料緩衝區
 * @param       len buffer 長度
 * @param       start 傳出找到的 JPEG 起始位置
 * @param       end 傳出找到的 JPEG 結束位置
 * @return      true 表示找到一個完整的 JPEG frame
 * @exception   NA
 * @property    JPEG 幀檢測邏輯
—————————————————————————————————————————————————————————————————————————————————*/
bool TFT_LCD_JPEG_Find_JPEG_Frame(uint8_t *buffer, size_t len, size_t *start, size_t *end);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       清除 MJPEG 播放相關的圖像緩衝與元件
 * @param       NA
 * @return      NA
 * @exception   NA
 * @property    圖像資源釋放
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_LCD_JPEG_Cleanup();

esp_err_t TFT_LCD_JPEG_Start_Frames_Playback(const char *path, const int play_times, const int target_fps);
void TFT_LCD_JPEG_Stop_Frames_Playback();
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       設定 MJPEG 播放的螢幕面板與 framebuffer 大小
 * @param       panel 螢幕面板
 * @param       fb_size framebuffer 大小
 * @param       is_spi 是否使用 SPI 路徑
 * @param       panel_w 螢幕寬度
 * @param       panel_h 螢幕高度
 * @return      NA
 * @exception   NA
 * @property    MJPEG 播放設定
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_LCD_JPEG_Set_Panel_Handle(esp_lcd_panel_handle_t panel, size_t fb_size, bool is_spi, uint16_t panel_w, uint16_t panel_h);
void TFT_LCD_JPEG_Show_FPS(bool state);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       获取 JPEG 解码器句柄
 * @param       NA
 * @return      jpeg_decoder_handle_t 解码器句柄
 * @exception   NA
 * @property    获取 JPEG 解码器句柄
—————————————————————————————————————————————————————————————————————————————————*/ 
jpeg_decoder_handle_t TFT_LCD_JPEG_Get_Handle(void);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       设置 JPEG 解码器句柄
 * @param       decoder_handle 解码器句柄
 * @return      NA
 * @exception   NA
 * @property    设置 JPEG 解码器句柄
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_LCD_JPEG_Set_Decoder_Handle(jpeg_decoder_handle_t decoder_handle);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       获取面板信息
 * @param       panel_w 面板宽度
 * @param       panel_h 面板高度
 * @param       is_spi 是否是 SPI 接口
 * @param       use_rgb888 是否使用 RGB888
 * @return      NA
 * @exception   NA
 * @property    获取面板信息
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_LCD_JPEG_Get_Panel_Info( uint16_t *panel_w, uint16_t *panel_h, bool *is_spi, bool *use_rgb888);
#endif
