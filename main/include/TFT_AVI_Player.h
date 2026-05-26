#ifndef _TFT_AVI_PLAYER_H_
#define _TFT_AVI_PLAYER_H_

#include "esp_err.h"
#include <stdbool.h>
// #include "lvgl.h"
#include "codec_driver.h"
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器初始化
 * @param       codec_config CODEC 配置
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 AVI 播放器初始化
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AVI_Player_Init(Codec_Driver_Config_t codec_config);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器反初始化
 * @param       NA
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器反初始化
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_AVI_Player_Deinit(void);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器播放
 * @param       filename AVI 文件路径
 * @param       loop 是否循环播放
 * @param       rotation_angle 旋转角度：0, 90, 180, 270 (不要旋转,很卡.生成avi文件的时候直接生成旋转的文件)
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 AVI 播放器播放
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AVI_Player_Play(const char *filename, bool loop);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器停止播放
 * @param       NA
 * @return      NA
 * @exception   NA
 * @property    核心组件 AVI 播放器停止播放
—————————————————————————————————————————————————————————————————————————————————*/
void TFT_AVI_Player_Stop(void);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 AVI 播放器获取播放状态
 * @param       NA
 * @return      true 正在播放
 * @return      false 未播放
 * @exception   NA
 * @property    核心组件 AVI 播放器获取播放状态
—————————————————————————————————————————————————————————————————————————————————*/
bool TFT_AVI_Player_Is_Playing(void);
#endif // _TFT_AVI_PLAYER_H_

