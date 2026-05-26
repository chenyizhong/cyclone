/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP LCB 通讯与控制
 * @author StoneTang
 * @date 2025-12-10
 * @version N/A
 * @property ：LCB 串口通信与指令收发封装
—————————————————————————————————————————————————————————————————————————————————*/

#include "lcb.h"

#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// CRC8 查表（低 4 位）。
const uint8_t System_HAL_CRC8_Table[16] = 
{
    0x00, 0x31, 0x62, 0x53, 0xC4, 0xF5, 0xA6, 0x97,
    0xB9, 0x88, 0xDB, 0xEA, 0x7D, 0x4C, 0x1F, 0x2E
};

static const char *TAG = "lcb";
static HAL_LCB_Config_t *g_lcb_config = NULL;
static TaskHandle_t g_lcb_keepalive_task = NULL;
static bool g_lcb_keepalive_use_tm = true;
static uint32_t g_lcb_keepalive_period_ms = 500;
static uint8_t g_lcb_keepalive_address = 0xFF;
static TaskHandle_t g_lcb_tm_service_task = NULL;
static uint32_t g_lcb_tm_heartbeat_ms = 500;
static uint8_t g_lcb_tm_address = 0xFF;
static bool g_lcb_tx_log_enabled = true;
static bool g_lcb_rx_log_enabled = true;
static bool g_lcb_tm_poll_enabled = false;

// TM 指令到家用表命令的映射与长度计算。
static bool TM_Command_Define(tm_cmd_id_t cmd_id, uint8_t *cmd_code, uint8_t *tx_len)
{
    uint8_t dcmd = 0xFF;
    switch (cmd_id) {
        case TM_CMD_ERP_WAKEUP:           dcmd = DCMD_SET_EUP_MODE; break;
        case TM_CMD_INIT:                 dcmd = DCMD_SET_INITIAL; break;
        case TM_CMD_GET_STATUS:           dcmd = DCMD_GET_LCB_STATUS; break;
        case TM_CMD_GET_ERR:              dcmd = DCMD_GET_ERROR_CODE; break;
        case TM_CMD_GET_VERSION:          dcmd = DCMD_GET_VERSION; break;
        case TM_CMD_SKIP_ERR:             dcmd = DCMD_SET_SKIP_CURRENT_ERROR; break;
        case TM_CMD_SET_INCLINE_ACTION:   dcmd = DCMD_SET_INCLINE_ACTION; break;
        case TM_CMD_SET_MOTOR_RPM:        dcmd = DCMD_SET_MOTOR_RPM; break;
        case TM_CMD_GET_ROLLER_RPM:       dcmd = DCMD_GET_ROLLER_RPM; break;
        case TM_CMD_GET_MOTOR_RPM:        dcmd = DCMD_GET_MOTOR_RPM; break;
        case TM_CMD_GET_INCLINE_LOCATION: dcmd = DCMD_GET_INCLINE_LOCATION; break;
        case TM_CMD_SET_INCLINE_LEVEL:    dcmd = DCMD_SET_INCLINE_LOCATION; break;
        case TM_CMD_GET_TREADMILL_IN_USED:dcmd = DCMD_GET_TREADMILL_IN_USED; break;
        case TM_CMD_GET_TREADMILL_STATUS: dcmd = DCMD_GET_TREADMILL_STATUS; break;
        case TM_CMD_PWM_ADD_STEP:         dcmd = DCMD_SET_PWM_ADD_STEP; break;
        case TM_CMD_PWM_DEC_STEP:         dcmd = DCMD_SET_PWM_DEC_STEP; break;
        case TM_CMD_E_STOP:
            *cmd_code = 0x96;
            *tx_len = 1;
            return true;
        default:
            return false;
    }

    *cmd_code = LCB_Digital_Communication_Home[dcmd][0];
    *tx_len = LCB_Digital_Communication_Home[dcmd][1];
    return true;
}

// 过滤家用表日志，仅保留关键指令。
static bool LCB_Should_Log_DCMD(uint8_t cmd_id)
{
    switch (cmd_id) {
        case DCMD_SET_MOTOR_RPM:
        case DCMD_SET_PWM_ADD_STEP:
        case DCMD_SET_PWM_DEC_STEP:
        case DCMD_SET_INCLINE_ACTION:
        case DCMD_SET_INCLINE_LOCATION:
        case DCMD_SET_EUP_MODE:
        case DCMD_SET_INITIAL:
        case DCMD_SET_SKIP_CURRENT_ERROR:
        case DCMD_SET_OPERATING_STATUS:
        case DCMD_SET_MOTOR_SPECIFICATION:
        case DCMD_GET_TREADMILL_STATUS:
        case DCMD_GET_TREADMILL_IN_USED:
            return true;
        default:
            return false;
    }
}

// 过滤 TM 日志，仅保留关键指令。
static bool LCB_Should_Log_TM(tm_cmd_id_t cmd_id)
{
    switch (cmd_id) {
        case TM_CMD_ERP_WAKEUP:
        case TM_CMD_INIT:
        case TM_CMD_SKIP_ERR:
        case TM_CMD_SET_INCLINE_ACTION:
        case TM_CMD_SET_INCLINE_LEVEL:
        case TM_CMD_SET_MOTOR_RPM:
        case TM_CMD_PWM_ADD_STEP:
        case TM_CMD_PWM_DEC_STEP:
        case TM_CMD_E_STOP:
        case TM_CMD_GET_TREADMILL_STATUS:
        case TM_CMD_GET_TREADMILL_IN_USED:
            return true;
        default:
            return false;
    }
}

// 打印发送帧（按开关控制）。
static void LCB_Log_Tx_Frame(const uint8_t *frame, uint8_t len, bool log_enabled)
{
    if (!g_lcb_tx_log_enabled || !log_enabled) {
        return;
    }
    char line[3 * 8 + 1] = {0};
    size_t pos = 0;
    for (uint8_t i = 0; i < len; ++i) {
        int written = snprintf(&line[pos], sizeof(line) - pos, "%02X%s",
                               frame[i], (i + 1 < len) ? " " : "");
        if (written <= 0) {
            break;
        }
        pos += (size_t)written;
        if (pos >= sizeof(line)) {
            break;
        }
    }
    ESP_LOGI(TAG, "TX: %s", line);
}

// 直接发送原始指令（不走命令表）。
void LCB_Digtal_Command_Send_Raw(uint8_t address, uint8_t cmd_code, uint8_t tx_len, uint32_t data_in)
{
    if (tx_len > 2) {
        ESP_LOGW(TAG, "raw unsupported tx_len=%u for cmd=0x%02X", tx_len, cmd_code);
        return;
    }

    uint8_t frame_buf[2 + 1 + 1 + 2 + 1] = {0};
    uint8_t frame_idx = 0;

    frame_buf[frame_idx++] = 0x00;
    frame_buf[frame_idx++] = address;
    frame_buf[frame_idx++] = cmd_code;
    frame_buf[frame_idx++] = tx_len;

    if (tx_len == 1) {
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    } else if (tx_len == 2) {
        frame_buf[frame_idx++] = (uint8_t)((data_in >> 8) & 0xFF);
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    }

    {
        uint8_t crc = System_HAL_CRC8_Check(frame_buf, frame_idx);
        frame_buf[frame_idx++] = crc;
    }
    LCB_Log_Tx_Frame(frame_buf, frame_idx, false);
    uart_write_bytes(g_lcb_config->Digital.UART_Port, (const char *)frame_buf, frame_idx);
    vTaskDelay(pdMS_TO_TICKS(10)); // 发送间隔至少 10ms，避免总线冲突
}

// 通讯保活任务：周期发送状态查询。
static void LCB_Comms_Keepalive_Task(void *arg)
{
    (void)arg;
    while (true) {
        if (g_lcb_config != NULL) {
            uint8_t cmd_code = 0;
            uint8_t tx_len = 0;
            if (g_lcb_keepalive_use_tm) {
                if (!TM_Command_Define(TM_CMD_GET_STATUS, &cmd_code, &tx_len)) {
                    vTaskDelay(pdMS_TO_TICKS(g_lcb_keepalive_period_ms));
                    continue;
                }
            } else {
                cmd_code = LCB_Digital_Communication_Home[DCMD_GET_LCB_STATUS][0];
                tx_len = LCB_Digital_Communication_Home[DCMD_GET_LCB_STATUS][1];
            }

            LCB_Digtal_Command_Send_Raw(g_lcb_keepalive_address, cmd_code, tx_len, 0);
            LCB_HAL_UART_RX_Process_Task();
        }
        vTaskDelay(pdMS_TO_TICKS(g_lcb_keepalive_period_ms));
    }
}

// 初始化 LCB 配置默认值
void LCB_Config_Default_Init(HAL_LCB_Config_t *Config)
{
    if (Config == NULL) { // 空指针保护
        return; // 直接返回
    }

    memset(Config, 0, sizeof(*Config)); // 清空配置结构体
    Config->LCB_Control_Type = LCB_CTL_TYPE_DIGTAL; // 设置为数字控制
    Config->Digital.UART_Port = LCB_UART_PORT_DEFAULT; // 默认 UART 端口
    Config->Digital.UART_BaudRate = LCB_UART_BAUDRATE_DEFAULT; // 默认波特率
    Config->Digital.UART_DE_IO = LCB_UART_DE_IO_DEFAULT; // 默认 DE 引脚
    Config->Digital.UART_TX_IO = LCB_UART_TX_IO_DEFAULT; // 默认 TX 引脚
    Config->Digital.UART_RX_IO = LCB_UART_RX_IO_DEFAULT; // 默认 RX 引脚
}

// 初始化 LCB 数字串口（RS485）
static void LCB_HAL_Digital_Initial(HAL_LCB_Digital_Config_t *Config)
{
    const uart_config_t uart_config = { // UART 配置参数
        .baud_rate = Config->UART_BaudRate, // 设置波特率
        .data_bits = UART_DATA_8_BITS, // 8 数据位
        .parity = UART_PARITY_DISABLE, // 无校验
        .stop_bits = UART_STOP_BITS_1, // 1 停止位
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, // 禁用流控
        .source_clk = UART_SCLK_DEFAULT, // 默认时钟源
    };

    ESP_ERROR_CHECK(uart_driver_install(Config->UART_Port, 256, 0, 0, NULL, 0)); // 安装 UART 驱动
    ESP_ERROR_CHECK(uart_param_config(Config->UART_Port, &uart_config)); // 配置 UART 参数
    ESP_ERROR_CHECK(uart_set_pin(Config->UART_Port,
                                 Config->UART_TX_IO,
                                 Config->UART_RX_IO,
                                 Config->UART_DE_IO,
                                 UART_PIN_NO_CHANGE)); // 设置 UART 引脚
    ESP_ERROR_CHECK(uart_set_mode(Config->UART_Port, UART_MODE_RS485_HALF_DUPLEX)); // 设置半双工 RS485 模式
}

// LCB 总初始化入口（根据配置初始化）
void LCB_Initial(HAL_LCB_Config_t *Config)
{
    if (Config == NULL) { // 空指针保护
        return; // 直接返回
    }

    g_lcb_config = Config; // 保存全局配置
    if (Config->LCB_Control_Type == LCB_CTL_TYPE_DIGTAL) { // 数字控制类型
        LCB_HAL_Digital_Initial(&Config->Digital); // 初始化数字串口外设
    }

    return;
}

// 启动通讯保活任务。
void LCB_Comms_Keepalive_Start(bool use_tm, uint8_t address, uint32_t period_ms)
{
    g_lcb_keepalive_use_tm = use_tm;
    g_lcb_keepalive_address = address;
    g_lcb_keepalive_period_ms = (period_ms == 0) ? 500 : period_ms;

    if (g_lcb_keepalive_task != NULL) {
        return;
    }

    xTaskCreate(LCB_Comms_Keepalive_Task,
                "lcb_keepalive",
                2048,
                NULL,
                tskIDLE_PRIORITY + 1,
                &g_lcb_keepalive_task);
}

// 停止通讯保活任务。
void LCB_Comms_Keepalive_Stop(void)
{
    if (g_lcb_keepalive_task == NULL) {
        return;
    }
    TaskHandle_t task = g_lcb_keepalive_task;
    g_lcb_keepalive_task = NULL;
    vTaskDelete(task);
}

// 构建并发送数字指令帧（家用表）
static void LCB_Digtal_Command_Send_Tx(uint8_t cmd_id, uint32_t data_in)
{
    const uint8_t cmd_code = LCB_Digital_Communication_Home[cmd_id][0]; // 获取命令码
    const uint8_t tx_len = LCB_Digital_Communication_Home[cmd_id][1]; // 获取发送长度

    if (tx_len > 2) { // 当前只支持 0~2 字节数据
        ESP_LOGW(TAG, "unsupported tx_len=%u for cmd=0x%02X", tx_len, cmd_code); // 打印警告
        return; // 直接返回
    }
    // 缓冲区长度 = 帧头2字节 + 命令1字节 + 长度1字节 + 数据N字节 + CRC1字节
    uint8_t frame_buf[2 + 1 + 1 + 2 + 1] = {0}; // 最大支持tx_len=2，预留足够空间
    uint8_t frame_idx = 0; // 当前填充索引

    // 填充帧头（固定为0x00 + 0xFF，和真实代码完全一致）
    frame_buf[frame_idx++] = 0x00; // 帧头字节1
    frame_buf[frame_idx++] = 0xFF; // 帧头字节2

    // 填充命令码和数据长度
    frame_buf[frame_idx++] = cmd_code; // 命令码
    frame_buf[frame_idx++] = tx_len; // 数据长度

    // 填充数据内容（根据tx_len截取data_in的字节）
    if (tx_len == 1) { // 1 字节直接发低位
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    } else if (tx_len == 2) { // 2 字节高位->低位
        frame_buf[frame_idx++] = (uint8_t)((data_in >> 8) & 0xFF);
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    }

    // 计算CRC8校验（范围：帧头1~数据内容，和真实代码一致）
    uint16_t crc_calc_len = frame_idx; // 校验长度=当前已填充的字节数（不含CRC）
    frame_buf[frame_idx++] = System_HAL_CRC8_Check(frame_buf, crc_calc_len); // 计算并填充 CRC

    const bool log_enabled = LCB_Should_Log_DCMD(cmd_id);
    LCB_Log_Tx_Frame(frame_buf, frame_idx, log_enabled);
    // 5. 发送数据（复用真实代码的UART端口和超时逻辑）
    uart_write_bytes(g_lcb_config->Digital.UART_Port, (const char *)frame_buf, frame_idx); // 发送帧数据

    if (log_enabled) {
        ESP_LOGI(TAG, "send cmd=0x%02X len=%u", cmd_code, tx_len); // 打印发送日志
    }
    vTaskDelay(pdMS_TO_TICKS(10)); // 发送间隔至少 10ms，避免总线冲突
}

// 构建并发送数字指令帧（商用 TM 表）
static void LCB_Digtal_Command_Send_Tx_TM(tm_cmd_id_t cmd_id, uint32_t data_in)
{
    uint8_t cmd_code = 0;
    uint8_t tx_len = 0;
    if (!TM_Command_Define(cmd_id, &cmd_code, &tx_len)) {
        ESP_LOGW(TAG, "TM undefined cmd id=%u", cmd_id);
        return;
    }

    if (tx_len > 2) {
        ESP_LOGW(TAG, "TM unsupported tx_len=%u for cmd=0x%02X", tx_len, cmd_code);
        return;
    }

    uint8_t frame_buf[2 + 1 + 1 + 2 + 1] = {0};
    uint8_t frame_idx = 0;

    frame_buf[frame_idx++] = 0x00;
    frame_buf[frame_idx++] = g_lcb_tm_address;
    frame_buf[frame_idx++] = cmd_code;
    frame_buf[frame_idx++] = tx_len;

    if (tx_len == 1) {
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    } else if (tx_len == 2) {
        frame_buf[frame_idx++] = (uint8_t)((data_in >> 8) & 0xFF);
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    }

    uint8_t crc = System_HAL_CRC8_Check(frame_buf, frame_idx);
    frame_buf[frame_idx++] = crc;
    const bool log_enabled = LCB_Should_Log_TM(cmd_id);
    LCB_Log_Tx_Frame(frame_buf, frame_idx, log_enabled);
    uart_write_bytes(g_lcb_config->Digital.UART_Port, (const char *)frame_buf, frame_idx);
    if (log_enabled) {
        ESP_LOGI(TAG, "send TM cmd=0x%02X len=%u", cmd_code, tx_len);
    }
    vTaskDelay(pdMS_TO_TICKS(10)); // 发送间隔至少 10ms，避免总线冲突
}

// 发送 LCB 指令（带参数校验与初始化检查）
void LCB_Command_Send(uint8_t Command_ID, uint32_t Data_In)
{
    if (g_lcb_config == NULL) { // 未初始化保护
        ESP_LOGW(TAG, "LCB not initialized"); // 打印警告
        return; // 直接返回
    }

    if (Command_ID > DCMD_ASSCESS_SERIAL_NUMBER) { // 指令范围检查
        ESP_LOGW(TAG, "invalid cmd id=%u", Command_ID); // 打印警告
        return; // 直接返回
    }

    LCB_Digtal_Command_Send_Tx(Command_ID, Data_In); // 发送数字指令
}

// 发送商用 TM 指令（仅发送，不处理接收）。
void LCB_Command_Send_TM(tm_cmd_id_t Command_ID, uint32_t Data_In)
{
    if (g_lcb_config == NULL) {
        ESP_LOGW(TAG, "LCB not initialized");
        return;
    }
    LCB_Digtal_Command_Send_Tx_TM(Command_ID, Data_In);
}

// 设置跑步机速度（RPM）
void LCB_Treadmill_Speed_Set(uint16_t speed_value)
{
    LCB_Command_Send_TM(TM_CMD_SET_MOTOR_RPM, speed_value);
}

// 设置跑步机坡度
void LCB_Treadmill_Incline_Set(uint16_t incline_value)
{
    LCB_Command_Send_TM(TM_CMD_SET_INCLINE_LEVEL, incline_value);
}

// 跑步机加速步进（PWM Step）
void LCB_Treadmill_Speed_Step_Up(uint16_t step_value)
{
    LCB_Command_Send_TM(TM_CMD_PWM_ADD_STEP, step_value);
}

// 跑步机减速步进（PWM Step）
void LCB_Treadmill_Speed_Step_Down(uint16_t step_value)
{
    LCB_Command_Send_TM(TM_CMD_PWM_DEC_STEP, step_value);
}

// 停止跑步机速度
void LCB_Treadmill_Speed_Stop(void)
{
    LCB_Command_Send_TM(TM_CMD_SET_MOTOR_RPM, 0);
}

// 停止坡度动作
void LCB_Treadmill_Incline_Stop(void)
{
    LCB_Command_Send_TM(TM_CMD_SET_INCLINE_ACTION, INCLINE_ACTION_STOP);
}

// 跑步机开始运行
void LCB_Treadmill_Start(void)
{
    LCB_Command_Send_TM(TM_CMD_E_STOP, 0x00); // 解除急停（如有）
}

// 跑步机停止运行（含速度/坡度停止）
void LCB_Treadmill_Stop(void)
{
    LCB_Treadmill_Speed_Stop();
    LCB_Treadmill_Incline_Stop();
}
// 串口接收缓冲最大长度（字节）。
uint32_t RX_Lenght = 300;
// LCB 串口接收处理（读取并打印收到的数据）
uint8_t LCB_HAL_UART_RX_Process_Task(void)
{
    if (g_lcb_config == NULL) { // 未初始化保护
        ESP_LOGW(TAG, "LCB not initialized"); // 打印警告
        return 0; // 返回 0 字节
    }
    uint8_t RX_Buffer[300]; // 接收缓冲区
    int rxBytes = 0; // 本次接收长度
    int rxBytes_Last = 0;//上一次接收的数据长度
    bool re_receive = false;//是否重新接收数据，仅重新读取一次。crc校验失败时，重新接收一次，预防数据没有接收完
    do{
        // 调试日志：Automation_Debug_Log(TAG,"LCB 串口接收开始");
        // 接收数据，数据的长度是这一包应该收到的长度
        rxBytes = uart_read_bytes(LCB_UART_PORT_DEFAULT, &RX_Buffer[rxBytes_Last], RX_Lenght,  pdMS_TO_TICKS(300)); // 读取串口数据
        if (g_lcb_rx_log_enabled) {
            if (rxBytes >= 3 && RX_Buffer[0] == 0x01 && RX_Buffer[2] == 0x71) {
                // 过滤心跳状态回包（0x71），避免刷屏
                continue;
            }
            if (rxBytes >= 3) {
                const uint8_t cmd = RX_Buffer[2];
                if (cmd == LCB_Digital_Communication_Home[TM_CMD_SET_MOTOR_RPM][0] ||
                    cmd == LCB_Digital_Communication_Home[TM_CMD_SET_INCLINE_LEVEL][0]) {
                    continue;
                }
            }
            printf("RX_Buffer:"); // 打印接收缓冲提示
            for(uint8_t Loop = 0; Loop < rxBytes; ++Loop) // 打印接收字节
            {
                printf("0x%02X ",RX_Buffer[Loop]); // 打印每个字节
            }
            printf("\n"); // 换行
        }
        // 如果接收到数据
        if (rxBytes) // 有数据则累加长度
        {
            rxBytes += rxBytes_Last; //加上上次接收到的数据长度
            // 调试日志：Automation_Debug_Log(TAG,"LCB 串口接收结束");
        }
    } while(re_receive);


    // 当发送数据为获取状态时候 根据此处来判断RS485接的类型是什么 
    // 当state = 0xff 和 length = 0xff 时候 在判断 crc位置来判断设备

    return rxBytes; // 返回接收长度
}



/** ——————————————————————————————————————————————————————————————————————————————
 * @brief   System HAL 核心组件 CRC数据校验数据
 * @param pby_Data      要校验数据阵列输入指针
 * @param by_Length     要校验数据长度
 * @return  校验结果值
 * @exception NA
 * @property ：System HAL 核心组件 CRC数据校验数据
—————————————————————————————————————————————————————————————————————————————————*/
// CRC8 校验计算
uint8_t System_HAL_CRC8_Check(uint8_t *pby_Data, uint16_t by_Length)
{
    uint8_t by_CRC = 0; // CRC 初始值
    uint8_t by_Temp = 0; // 临时变量
    uint8_t by_Data = 0; // 当前数据

    for(uint16_t by_Loop = 0; by_Loop < by_Length; by_Loop++){ // 遍历所有字节
        by_Data  = *(pby_Data + by_Loop); // 取出当前字节

        by_Temp  = (by_CRC >> 4); // 取 CRC 高 4 位
        by_CRC   <<= 4; // CRC 左移 4 位
        by_CRC   ^= System_HAL_CRC8_Table[by_Temp ^ (by_Data >> 4)]; // 高 4 位查表

        by_Temp  = (by_CRC >> 4); // 取 CRC 高 4 位
        by_CRC   <<= 4; // CRC 左移 4 位
        by_CRC   ^= System_HAL_CRC8_Table[by_Temp ^ (by_Data & 0x0F)]; // 低 4 位查表
    }
    return (by_CRC); // 返回 CRC 校验值
}


// 旧版数字指令发送（保留兼容）
void LCB_Digtal_Command_Send(uint8_t Command_ID,uint32_t Data_In)
{

    LCB_Digtal_Command_Send_Tx(Command_ID,Data_In);             // 发送命令

}
// 商用机型需要持续通讯，否则会自动进入 ErP
void LCB_Start_Init_Send(void)
{
    // 休眠唤醒
    LCB_Command_Send_TM(TM_CMD_ERP_WAKEUP, 0); // 0xFF/0x00: ErP/EUPs 模式切换/唤醒
    LCB_HAL_UART_RX_Process_Task();

    // 商用 TM 初始化流程（按协议顺序发送）
    LCB_Command_Send_TM(TM_CMD_INIT, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send_TM(TM_CMD_GET_TREADMILL_STATUS, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send_TM(TM_CMD_GET_TREADMILL_IN_USED, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send_TM(TM_CMD_E_STOP, 0x00); // 如急停触发，尝试解除
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send_TM(TM_CMD_SKIP_ERR, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send_TM(TM_CMD_SET_INCLINE_ACTION, INCLINE_ACTION_STOP);
    LCB_HAL_UART_RX_Process_Task();
    
}

// TM 通讯服务任务：初始化后周期轮询。
static void LCB_TM_Service_Task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(1000)); // 上电后等待 1s 再初始化
    if (g_lcb_config == NULL) {
        vTaskDelete(NULL);
        return;
    }
    LCB_Start_Init_Send();

    while (true) {
        if (g_lcb_tm_poll_enabled) {
            LCB_Command_Send_TM(TM_CMD_GET_MOTOR_RPM, 0);
            LCB_HAL_UART_RX_Process_Task();
            LCB_Command_Send_TM(TM_CMD_GET_INCLINE_LOCATION, 0);
            LCB_HAL_UART_RX_Process_Task();
        }
        vTaskDelay(pdMS_TO_TICKS(g_lcb_tm_heartbeat_ms));
    }
}

// 启动 TM 通讯服务线程。
void LCB_TM_Service_Start(uint8_t address, uint32_t heartbeat_ms)
{
    g_lcb_tm_address = address;
    g_lcb_tm_heartbeat_ms = (heartbeat_ms == 0) ? 500 : heartbeat_ms;

    if (g_lcb_tm_service_task != NULL) {
        return;
    }
    xTaskCreate(LCB_TM_Service_Task,
                "lcb_tm_service",
                3072,
                NULL,
                tskIDLE_PRIORITY + 1,
                &g_lcb_tm_service_task);
}

// 停止 TM 通讯服务线程。
void LCB_TM_Service_Stop(void)
{
    if (g_lcb_tm_service_task == NULL) {
        return;
    }
    TaskHandle_t task = g_lcb_tm_service_task;
    g_lcb_tm_service_task = NULL;
    vTaskDelete(task);
}

// 使能/关闭 TM 轮询开关。
void LCB_TM_Poll_Enable(bool enable)
{
    g_lcb_tm_poll_enabled = enable;
}

// 家用初始化流程发送（保持旧协议顺序）。
void LCB_Start_Init_Home_Send()
{
    // 示例：主动发命令，观察收发日志（家用）
    LCB_Command_Send(DCMD_SET_EUP_MODE, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_SET_INITIAL, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_GET_LCB_STATUS, 0);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_SET_OPERATING_STATUS,0);                      // 设定 操作状态 (紧急开关解除使用)
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_SET_OPERATING_STATUS,1);                      // 设定 操作状态 (紧急开关解除使用)
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_SET_SKIP_CURRENT_ERROR,0);                    // 设定 移除 目前错误码
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_SET_MOTOR_SPECIFICATION,0x1234);
    LCB_HAL_UART_RX_Process_Task();
    LCB_Command_Send(DCMD_SET_MOTOR_RPM,0);
    LCB_HAL_UART_RX_Process_Task();
    // LCB_Command_Send(DCMD_SET_INCLINE_LOCATION,INCLINE_DOWN_MIN);      // 发送速度
    // LCB_HAL_UART_RX_Process_Task();
    return;
}


#if 0

void LCB_Digital_Command_Send_Tx_ByTable(const uint8_t table[][2],
                                                uint8_t cmd_id, uint32_t data_in)
{
    const uint8_t cmd_code = table[cmd_id][0];
    const uint8_t tx_len   = table[cmd_id][1];

    if (tx_len > 2) {
        ESP_LOGW(TAG, "unsupported tx_len=%u for cmd=0x%02X", tx_len, cmd_code);
        return;
    }

    uint8_t frame_buf[2 + 1 + 1 + 2 + 1] = {0};
    uint8_t frame_idx = 0;

    frame_buf[frame_idx++] = 0x00;
    frame_buf[frame_idx++] = 0xFF; // LCB 地址

    frame_buf[frame_idx++] = cmd_code;
    frame_buf[frame_idx++] = tx_len;

    if (tx_len == 1) {
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    } else if (tx_len == 2) {
        frame_buf[frame_idx++] = (uint8_t)((data_in >> 8) & 0xFF);
        frame_buf[frame_idx++] = (uint8_t)(data_in & 0xFF);
    }

    uint8_t crc = System_HAL_CRC8_Check(frame_buf, frame_idx);
    frame_buf[frame_idx++] = crc;
    uart_write_bytes(g_lcb_config->Digital.UART_Port, (const char *)frame_buf, frame_idx);

    ESP_LOGI(TAG, "send cmd=0x%02X len=%u", cmd_code, tx_len);
}


#endif 
