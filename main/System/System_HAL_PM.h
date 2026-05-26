#pragma once

#define WAKEUP_IO_MAX 16

typedef enum 
{
    BOOT_POWER_ON = 0           ,   // BOOT 电源开启
    BOOT_UNKNOW_RESET           ,   // BOOT 未知唤醒
    BOOT_SLEEP_WAKEUP           ,   // BOOT 休眠唤醒
    BOOT_ENTER_ENG_WEB_OTA      ,   // BOOT 进入到WIFI OTA界面
    BOOT_EXIT_ENG_WEB_OTA       ,   // BOOT 从WIFI OTA界面退出
    BOOT_OTA_COMPLETED          ,   // BOOT OTA结束
} HAL_System_Boot_Status_e;

typedef struct 
{
    gpio_num_t Power_Enable_IO;    
    gpio_num_t Power_Fail_IO;   
    gpio_num_t Wakeup_IO[WAKEUP_IO_MAX];
    bool LowBoard_Enable;
    bool Wakeup_Level;
    float Power_Fail_R2_Kohm;
    float Power_Fail_R4_Kohm;
} HAL_System_PM_Config_t;

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 电源管理初始化
 * @param Config 系统设定档(包含所有硬件接口配置)
 * @return NA
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
void System_HAL_PM_Initial(HAL_System_PM_Config_t *Config) ;

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 电源管理开启
 * @param Power_Enable_IO 电源开启IO
 * @return NA
 * @exception NA
 * @property ： 电源管理开启
—————————————————————————————————————————————————————————————————————————————————*/
void System_HAL_PM_Power_On(gpio_num_t Power_Enable_IO) ;
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 电源管理进入睡眠
 * @param NA
 * @return NA
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
void System_HAL_PM_ToSleep(void);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 System_HAL 读取系统 启动状态
 * @param NA
 * @return Boot的状态 参考 HAL_System_Boot_Status_e
 *         BOOT_POWER_ON      正常电源开启后的Boot
 *         BOOT_SLEEP_WAKEUP  睡眠唤醒后的Boot
 *         BOOT_UNKNOW_RESET  不知名的Reset造成的Boot
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
uint8_t System_HAL_PM_Boot_Status_Get(void);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 System_HAL取 系统 启动状态 检查
 * @param NA
 * @return NA
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
void System_HAL_PM_Boot_Status_Check(void);
