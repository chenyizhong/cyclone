/** ——————————————————————————————————————————————————————————————————————————————
 * @brief System HAL 电源管理
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：系统电源管理与休眠唤醒控制
—————————————————————————————————————————————————————————————————————————————————*/
#include "System_.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"

/** @brief 组件内部 宏/数组 定义*/
static const char *TAG = "System_HAL_PowerManagment";
HAL_System_PM_Config_t *System_PM_Config;
static RTC_NOINIT_ATTR bool System_Sleep_Status;    // 系统睡眠状态
static RTC_NOINIT_ATTR uint16_t Boot_Memory; // Boot存储数据
static RTC_NOINIT_ATTR uint8_t System_Boot_Status;

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 电源管理初始化
 * @param Config 系统设定档(包含所有硬件接口配置)
 * @return NA
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
// 电源管理初始化：保存配置与默认状态
void System_HAL_PM_Initial(HAL_System_PM_Config_t *Config) 
{

    System_PM_Config = Config; // 保存电源管理配置

    // System_HAL_PM_Power_On(System_PM_Config->Power_Enable_IO); // 打开电源使能
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 电源管理开启
 * @param Power_Enable_IO 电源开启IO
 * @return NA
 * @exception NA
 * @property ： 电源管理开启
—————————————————————————————————————————————————————————————————————————————————*/
// 电源打开：控制电源使能引脚
void System_HAL_PM_Power_On(gpio_num_t Power_Enable_IO) 
{
    gpio_config_t GPIO_Config =  // 电源使能脚配置
    {
        .intr_type = GPIO_INTR_DISABLE,     //disable interrupt
        .mode = GPIO_MODE_OUTPUT,           //set as output mode
        .pin_bit_mask = (1ULL << Power_Enable_IO) ,
        .pull_down_en = 0,                  //disable pull-down mode
        .pull_up_en = 0,                    //disable pull-up mode
    };
    gpio_config(&GPIO_Config); // 应用 GPIO 配置
    gpio_set_level(Power_Enable_IO, 1); // 输出使能电平
    vTaskDelay(pdMS_TO_TICKS(10)); // 等待电源稳定
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 电源管理进入睡眠
 * @param NA
 * @return NA
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
// 进入低功耗休眠流程
void System_HAL_PM_ToSleep(void)
{
    uint64_t GPIO_Mask = 0;  // 唤醒 IO 掩码

    GUI_TFT_LCD_SetErP_OnOff(true); // 进入低功耗显示模式

    /*隔离所有IO口，确保没有IO会额外耗电，其中会自动切断 PowerEN脚位 供电控制 */
    esp_sleep_config_gpio_isolate(); // 隔离 GPIO

    GPIO_Mask = 0; // 清空掩码
    for(uint8_t Loop = 0; Loop < WAKEUP_IO_MAX; ++Loop) // 遍历唤醒 IO
    {
        if(System_PM_Config->Wakeup_IO[Loop] < 1) break; // 遇到无效 IO 则退出

        GPIO_Mask |= BIT64(System_PM_Config->Wakeup_IO[Loop]); // 叠加唤醒 IO
    }   
    esp_sleep_enable_ext1_wakeup(GPIO_Mask,System_PM_Config->Wakeup_Level); // 使能 EXT1 唤醒

    System_Sleep_Status = 1; // 标记进入睡眠
    
    esp_deep_sleep_start();     // 进入深度睡眠
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 System_HAL 睡眠状态清除 
 * @param NA
 * @return NA
 * @exception NA
 * @property ：睡眠状态清除 
—————————————————————————————————————————————————————————————————————————————————*/
// 清除休眠状态标记
void System_HAL_PM_Sleep_Status_Clear(void)
{
    System_Sleep_Status = 0; // 清除睡眠状态
}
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
// 获取当前启动状态
uint8_t System_HAL_PM_Boot_Status_Get(void)
{
    return System_Boot_Status; // 返回启动状态
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 System_HAL取 系统 启动状态 检查
 * @param NA
 * @return NA
 * @exception NA
 * @property ： 电源管理初始化
—————————————————————————————————————————————————————————————————————————————————*/
// 启动状态检查与更新
void System_HAL_PM_Boot_Status_Check(void)
{
    // 1. 先看是不是从睡眠唤醒
    esp_sleep_wakeup_cause_t wake_cause = esp_sleep_get_wakeup_cause(); // 获取唤醒原因
    if (wake_cause != ESP_SLEEP_WAKEUP_UNDEFINED) { // 非 UNDEFINED 则为睡眠唤醒
        // 只要 wake cause 不是 UNDEFINED，就说明是从 Deep-sleep 回来的
        System_Boot_Status = BOOT_SLEEP_WAKEUP; // 标记为睡眠唤醒
        System_HAL_PM_Sleep_Status_Clear(); // 清除睡眠标记
        ESP_LOGI(TAG, "BOOT_SLEEP_WAKEUP, wake_cause=%d", (int)wake_cause); // 打印唤醒原因
        return; // 结束检查
    }

    // 2. 不是睡眠唤醒，再看复位原因
    esp_reset_reason_t reset_cause = esp_reset_reason(); // 获取复位原因

    switch (reset_cause) { // 根据复位原因更新状态
    case ESP_RST_POWERON:
        // 上电复位 -> 认为是正常开机
        System_Boot_Status = BOOT_POWER_ON; // 标记上电启动
        System_Sleep_Status = 0; // 清除睡眠标记
        ESP_LOGI(TAG, "BOOT_POWER_ON, reset_cause=ESP_RST_POWERON"); // 打印日志
        break;

    case ESP_RST_SW:
        // 软件调用 esp_restart() 之类
        ESP_LOGW(TAG, "Reset by software (ESP_RST_SW)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_PANIC:
        // 异常/崩溃导致的软件复位
        ESP_LOGE(TAG, "Reset due to panic/exception (ESP_RST_PANIC)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_INT_WDT:
        // 中断看门狗
        ESP_LOGE(TAG, "Reset due to interrupt watchdog (ESP_RST_INT_WDT)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_TASK_WDT:
        // 任务看门狗
        ESP_LOGE(TAG, "Reset due to task watchdog (ESP_RST_TASK_WDT)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_WDT:
        // 其他看门狗
        ESP_LOGE(TAG, "Reset due to other watchdog (ESP_RST_WDT)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_BROWNOUT:
        // 掉电/电压过低
        ESP_LOGE(TAG, "Reset due to brownout (ESP_RST_BROWNOUT)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_EXT:
        // 外部复位脚触发
        ESP_LOGW(TAG, "Reset by external pin (ESP_RST_EXT)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_SDIO:
        ESP_LOGW(TAG, "Reset by SDIO (ESP_RST_SDIO)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_JTAG:
        ESP_LOGW(TAG, "Reset by JTAG (ESP_RST_JTAG)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_EFUSE:
        ESP_LOGE(TAG, "Reset due to eFuse error (ESP_RST_EFUSE)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_PWR_GLITCH:
        ESP_LOGE(TAG, "Reset due to power glitch (ESP_RST_PWR_GLITCH)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_CPU_LOCKUP:
        ESP_LOGE(TAG, "Reset due to CPU lockup (ESP_RST_CPU_LOCKUP)"); // 打印日志
        goto unknow_reset;

    case ESP_RST_UNKNOWN:
    default:
        ESP_LOGW(TAG, "Reset reason unknown or unsupported, reset_cause=%d", (int)reset_cause); // 打印日志
        goto unknow_reset;
    }

    return; // 正常结束检查

unknow_reset:
    // 保留你原来的 OTA 三种状态不被覆盖的逻辑
    if ((System_Boot_Status != BOOT_ENTER_ENG_WEB_OTA) && // 非进入 OTA
        (System_Boot_Status != BOOT_EXIT_ENG_WEB_OTA) && // 非退出 OTA
        (System_Boot_Status != BOOT_OTA_COMPLETED)) { // 非 OTA 完成
        System_Boot_Status = BOOT_UNKNOW_RESET; // 标记未知复位
    }
}
