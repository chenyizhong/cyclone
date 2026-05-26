/** ——————————————————————————————————————————————————————————————————————————————
 * @brief System 配置
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：系统配置初始化与引脚设置
—————————————————————————————————————————————————————————————————————————————————*/
#include "System_.h"
#include "System_Config.h"
#include "Common.h"
#include "driver/i2c.h"

// 系统配置初始化：电源/中断/外设基础引脚
void System_Config_Initial(void)
{
    static HAL_System_Config_t System_Config = (HAL_System_Config_t) // 系统配置参数
    {
        .Project_Name = NULL, // 项目名占位
        .PM.Wakeup_IO[0] = BUZZER, // 禁用默认唤醒 IO
        .PM.Wakeup_Level = 0, // 默认唤醒电平
        .PM.Power_Enable_IO = POWER_EN,
    };
 
    System_Initial(&System_Config); // 执行系统初始化

    // 初始化tiny mcu
    static HAL_Sub_Board_Config_t SubBoard_Config = {
    .SubBoard_IIC[0].Enable = true,
   // .SubBoard_IIC[0].I2C_Harware_Or_Software_Type = SUB_I2C_HARDWARE,
    .SubBoard_IIC[0].I2C_Type = I2C_NUM_1,
    .SubBoard_IIC[0].SCL_IO = GPIO_NUM_8,
    .SubBoard_IIC[0].SDA_IO = GPIO_NUM_9,
    .SubBoard_IIC[0].INT_IO = GPIO_NUM_5,
    .SubBoard_IIC[0].I2C_Address = 0x53,
    .SubBoard_IIC[0].Sub_Board_IIC_FW_Path = "/usb/Johnson/FWF/SubBoar0.bin", // 子板I2C固件路径
    };
    SubBoard_Initial(&SubBoard_Config);

    

}
