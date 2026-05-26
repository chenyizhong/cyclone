#ifndef _LCB_H_
#define _LCB_H_

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/uart.h"

#include "LCB_Digital_Command.h"

// 默认 UART/RS485 配置（可按需在应用层覆盖）
#define LCB_UART_PORT_DEFAULT     UART_NUM_1
#define LCB_UART_BAUDRATE_DEFAULT 9600
#define LCB_UART_DE_IO_DEFAULT    GPIO_NUM_46
#define LCB_UART_TX_IO_DEFAULT    GPIO_NUM_51
#define LCB_UART_RX_IO_DEFAULT    GPIO_NUM_52

typedef enum
{
    LCB_CTL_TYPE_NA = 0,
    LCB_CTL_TYPE_DIGTAL,
} HAL_LCB_Control_Type_e;

typedef struct {
    uart_port_t UART_Port;
    int         UART_BaudRate;
    gpio_num_t  UART_DE_IO;
    gpio_num_t  UART_RX_IO;
    gpio_num_t  UART_TX_IO;
} HAL_LCB_Digital_Config_t;

typedef struct
{
    HAL_LCB_Control_Type_e LCB_Control_Type;
    HAL_LCB_Digital_Config_t Digital;
} HAL_LCB_Config_t;

/**
 * @brief 初始化默认 LCB 配置
 */
void LCB_Config_Default_Init(HAL_LCB_Config_t *Config);

/**
 * @brief 初始化 LCB（仅发送路径）
 */
void LCB_Initial(HAL_LCB_Config_t *Config);

/**
 * @brief 发送 LCB 命令（只发送，不处理接收）
 */
void LCB_Command_Send(uint8_t Command_ID, uint32_t Data_In);
/**
 * @brief 发送商用跑步机命令（TM 表）
 */
void LCB_Command_Send_TM(tm_cmd_id_t Command_ID, uint32_t Data_In);

/**
 * @brief 跑步机速度设置（直接发送数据，不做范围换算）
 */
void LCB_Treadmill_Speed_Set(uint16_t speed_value);

/**
 * @brief 跑步机升降设置（直接发送数据，不做范围换算）
 */
void LCB_Treadmill_Incline_Set(uint16_t incline_value);
/**
 * @brief 跑步机速度加速步进（PWM Step）
 */
void LCB_Treadmill_Speed_Step_Up(uint16_t step_value);
/**
 * @brief 跑步机速度减速步进（PWM Step）
 */
void LCB_Treadmill_Speed_Step_Down(uint16_t step_value);

/**
 * @brief 跑步机速度停止
 */
void LCB_Treadmill_Speed_Stop(void);

/**
 * @brief 跑步机升降停止
 */
void LCB_Treadmill_Incline_Stop(void);

/**
 * @brief 跑步机开始运行
 */
void LCB_Treadmill_Start(void);

/**
 * @brief 跑步机停止运行
 */
void LCB_Treadmill_Stop(void);
/**
 * @brief LCB 串口接收处理（阻塞读取一帧）
 */
uint8_t LCB_HAL_UART_RX_Process_Task(void);
/**
 * @brief CRC8 校验计算
 */
uint8_t System_HAL_CRC8_Check(uint8_t *pby_Data, uint16_t by_Length);
/**
 * @brief 商用 TM 初始化发送序列
 */
void LCB_Start_Init_Send(void);
/**
 * @brief 家用初始化发送序列
 */
void LCB_Start_Init_Home_Send(void);
/**
 * @brief 启动 LCB 通讯保活任务（周期发送状态查询）
 * @param use_tm true=商用 TM 表，false=家用表
 * @param address LCB 地址（0xFF 为广播）
 * @param period_ms 发送周期（毫秒）
 */
void LCB_Comms_Keepalive_Start(bool use_tm, uint8_t address, uint32_t period_ms);
/**
 * @brief 停止 LCB 通讯保活任务
 */
void LCB_Comms_Keepalive_Stop(void);
/**
 * @brief 启动跑步机 TM 通讯服务线程（初始化->心跳轮询）
 * @param address LCB 地址（0xFF 为广播）
 * @param heartbeat_ms 心跳周期（毫秒），0 使用默认 500ms
 */
void LCB_TM_Service_Start(uint8_t address, uint32_t heartbeat_ms);
/**
 * @brief 停止跑步机 TM 通讯服务线程
 */
void LCB_TM_Service_Stop(void);
/**
 * @brief 使能/关闭跑步机 TM 状态轮询（RPM/Incline）
 */
void LCB_TM_Poll_Enable(bool enable);
#endif
