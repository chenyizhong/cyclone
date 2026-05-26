/** ——————————————————————————————————————————————————————————————————————————————
 * @brief System HAL 基础模块
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：系统状态与基础硬件抽象
—————————————————————————————————————————————————————————————————————————————————*/
#include "System_.h"


/** @brief 组件内部 宏/数组 定义*/
static const char *TAG = "System";
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief System 初始化接口
 * @param Config  系统相关硬件接口配置输入
 * @return NA
 * @exception NA
 * @property ：核心组件 任务线程创建、相关设置初始化、关联其他组件接口 
—————————————————————————————————————————————————————————————————————————————————*/
// System 初始化：保存系统配置并做必要初始化
void System_Initial(HAL_System_Config_t *Config)
{
    System_HAL_PM_Boot_Status_Check();         // 系统Boot状态检查

    System_HAL_PM_Initial(&Config->PM); // 初始化电源管理
}
