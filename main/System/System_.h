#pragma once

#include "driver/gpio.h"

//FreeRTOS
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_sleep.h"

//core components
#include "System_HAL.h"
#include "GUI.h"

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief System 初始化接口
 * @param Config  系统相关硬件接口配置输入
 * @return NA
 * @exception NA
 * @property ：核心组件 任务线程创建、相关设置初始化、关联其他组件接口 
—————————————————————————————————————————————————————————————————————————————————*/
void System_Initial(HAL_System_Config_t *Config);
