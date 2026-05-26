/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP LCB 数字指令表
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：LCB 数字通信指令与长度表
—————————————————————————————————————————————————————————————————————————————————*/
#include "LCB_Digital_Command.h"

/* 数位通信命令数据数组（家用产品，0xFF 为未定长度） */
const uint8_t LCB_Digital_Communication_Home[][3] =
{   // 命令码, 发送长度, 接收长度
    { 0x70, 0, 0 }, // 指令: DCMD_SET_INITIAL
    { 0x74, 0, 0 }, // 指令: DCMD_SET_CALIBRATE
    { 0x7B, 2, 0 }, // 指令: DCMD_SET_CONSOLE_POWER
    { 0xF5, 1, 0 }, // 指令: DCMD_SET_INCLINE_ACTION
    { 0xFB, 2, 0 }, // 指令: DCMD_SET_ENDPOINT_INCLINE
    { 0xFD, 2, 0 }, // 指令: DCMD_SET_INCLINE_STROKE
    { 0x76, 0, 0 }, // 指令: DCMD_SET_SKIP_CURRENT_ERROR
    { 0x7A, 1, 1 }, // 指令: DCMD_SET_EUP_MODE
    { 0x71, 0, 0 }, // 指令: DCMD_GET_LCB_STATUS
    { 0x72, 0, 2 }, // 指令: DCMD_GET_ERROR_CODE
    { 0x73, 0, 2 }, // 指令: DCMD_GET_VERSION
    { 0x7C, 0, 2 }, // 指令: DCMD_GET_PROTOCOL_VERSION
    { 0x90, 2, 0 }, // 指令: DCMD_SET_MOTOR_SPECIFICATION
    { 0xF1, 2, 0 }, // 指令: DCMD_SET_MOTOR_RPM
    { 0xF2, 2, 0 }, // 指令: DCMD_SET_PWM_ADD_STEP
    { 0xF3, 2, 0 }, // 指令: DCMD_SET_PWM_DEC_STEP
    { 0xF4, 2, 0 }, // 指令: DCMD_SET_PWM_STOP_STEP
    { 0xF6, 2, 0 }, // 指令: DCMD_SET_INCLINE_LOCATION
    { 0xF7, 1, 0 }, // 指令: DCMD_SET_OPERATING_STATUS
    { 0xF0, 2, 2 }, // 指令: DCMD_SET_GET_MOTOR_RPM
    { 0xF8, 0, 2 }, // 指令: DCMD_GET_ROLLER_RPM
    { 0xF9, 0, 2 }, // 指令: DCMD_GET_MOTOR_RPM
    { 0xFA, 0, 2 }, // 指令: DCMD_GET_INCLINE_LOCATION
    { 0x91, 0, 1 }, // 指令: DCMD_GET_MOTOR_TYPE
    { 0x95, 0, 1 }, // 指令: DCMD_GET_TREADMILL_IN_USED
    { 0x97, 0, 2 }, // 指令: DCMD_GET_TREADMILL_STATUS
    { 0x58, 1, 0 }, // 指令: DCMD_SET_RESISTENCE_LEVEL
    { 0x61, 0, 0 }, // 指令: DCMD_SET_DEVICE_RESET
    { 0x62, 2, 0 }, // 指令: DCMD_SET_DEVICE
    { 0x67, 2, 0 }, // 指令: DCMD_SET_WATTS
    { 0x68, 2, 0 }, // 指令: DCMD_SET_RPM_GEAR_RATIO
    { 0x6C, 1, 0 }, // 指令: DCMD_SET_MACHINE_TYPE
    { 0x80, 2, 0 }, // 指令: DCMD_SET_INCLINE_PERCENT
    { 0x82, 1, 0 }, // 指令: DCMD_SET_ECB_ACTION
    { 0x85, 2, 0 }, // 指令: DCMD_SET_EMAGNETIC_CURRENT
    { 0x86, 2, 0 }, // 指令: DCMD_SET_RESISTANCE_TYPE
    { 0x48, 2, 0 }, // 指令: DCMD_SET_PWM
    { 0x63, 0, 2 }, // 指令: DCMD_GET_DEVICE_RPM
    { 0x64, 0, 2 }, // 指令: DCMD_GET_DEVICE_ADC
    { 0x81, 0, 2 }, // 指令: DCMD_GET_INCLINE_PERCENT
    { 0x83, 0, 1 }, // 指令: DCMD_GET_ECB_STATUS
    { 0x84, 0, 2 }, // 指令: DCMD_GET_ECB_COUNT
    { 0x8E, 0, 2 }, // 指令: DCMD_GET_WATTS
    { 0x75, 2, 1 }, // 指令: DCMD_UPDATE_FW
    { 0x50, 1, 6 }, // 指令: DCMD_GET_VERSION_NEW
    { 0x50, 4, 2 }, // 指令: DCMD_SET_SAVE_PWM
    { 0x50, 2, 3 }, // 指令: DCMD_GET_READ_PWM
    { 0x7D, 0xFF, 0xFF }, // 指令: DCMD_ASSCESS_SERIAL_NUMBER
};

// 对应指令字符串表（与上表顺序一致）。
const char *LCB_Digital_Communication_Home_String[] =
{
    "SET_INITIAL",
    "SET_CALIBRATE",
    "SET_CONSOLE_POWER",
    "SET_INCLINE_ACTION",
    "SET_ENDPOINT_INCLINE",
    "SET_INCLINE_STROKE",
    "SET_SKIP_CURRENT_ERROR",
    "SET_EUP_MODE",
    "GET_LCB_STATUS",
    "GET_ERROR_CODE",
    "GET_VERSION",
    "GET_PROTOCOL_VERSION",
    "SET_MOTOR_SPECIFICATION",
    "SET_MOTOR_RPM",
    "SET_PWM_ADD_STEP",
    "SET_PWM_DEC_STEP",
    "SET_PWM_STOP_STEP",
    "SET_INCLINE_LOCATION",
    "SET_OPERATING_STATUS",
    "SET_GET_MOTOR_RPM",
    "GET_ROLLER_RPM",
    "GET_MOTOR_RPM",
    "GET_INCLINE_LOCATION",
    "GET_MOTOR_TYPE",
    "GET_TREADMILL_IN_USED",
    "GET_TREADMILL_STATUS",
    "SET_RESISTENCE_LEVEL",
    "SET_DEVICE_RESET",
    "SET_DEVICE",
    "SET_WATTS",
    "SET_RPM_GEAR_RATIO",
    "SET_MACHINE_TYPE",
    "SET_INCLINE_PERCENT",
    "SET_ECB_ACTION",
    "SET_EMAGNETIC_CURRENT",
    "SET_RESISTANCE_TYPE",
    "SET_PWM",
    "GET_DEVICE_RPM",
    "GET_DEVICE_ADC",
    "GET_INCLINE_PERCENT",
    "GET_ECB_STATUS",
    "GET_ECB_COUNT",
    "GET_WATTS",
    "UPDATE_FW",
    "GET_VERSION_NEW",
    "SET_SAVE_PWM",
    "GET_READ_PWM",
    "ASSCESS_SERIAL_NUMBER",
};
