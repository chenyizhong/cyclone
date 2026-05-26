
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief Console APP  子程序
 * @author StoneTang,Hanzheng
 * @date 2025-12-10
 * @version N/A
 * @property ：Workout 演示流程与状态机控制
—————————————————————————————————————————————————————————————————————————————————*/
#include "Common.h"
#include <stdbool.h>
#include <limits.h>
#include "Keypad_ATCMD_Parse_String.h"
#include "esp_system.h"
#include "esp_random.h"
#include "esp_timer.h"

/** @brief 跑步机档位表（实机验证用）*/

#define TM_INCLINE_LEVEL_STEP_RAW 128U
#define TM_INCLINE_LEVEL_MIN_RAW 3200U
#define TM_INCLINE_LEVEL_MAX_RAW 24064U
#define TM_INCLINE_LEVELS \
    (((TM_INCLINE_LEVEL_MAX_RAW - TM_INCLINE_LEVEL_MIN_RAW) / TM_INCLINE_LEVEL_STEP_RAW) + 1U)

// 0: stop(0rpm)
// 1..24: speed = level * 0.5 (0.5 .. 12.0)
#define TM_SPEED_LEVELS 25

static const uint16_t TM_Speed_Level_Table[TM_SPEED_LEVELS] = {
    0x0000, // L0  : 0.0
    0x00B2, // L1  : 0.5  -> 178
    0x0166, // L2  : 1.0  -> 358
    0x021A, // L3  : 1.5  -> 538
    0x02CF, // L4  : 2.0  -> 719
    0x0383, // L5  : 2.5  -> 899
    0x0437, // L6  : 3.0  -> 1079
    0x04EB, // L7  : 3.5  -> 1259
    0x05A0, // L8  : 4.0  -> 1440
    0x0654, // L9  : 4.5  -> 1620
    0x0708, // L10 : 5.0  -> 1800
    0x07BC, // L11 : 5.5  -> 1980
    0x0871, // L12 : 6.0  -> 2161
    0x0925, // L13 : 6.5  -> 2341
    0x09D9, // L14 : 7.0  -> 2521
    0x0A8D, // L15 : 7.5  -> 2701
    0x0B42, // L16 : 8.0  -> 2882
    0x0BF6, // L17 : 8.5  -> 3062
    0x0CAA, // L18 : 9.0  -> 3242
    0x0D5E, // L19 : 9.5  -> 3422
    0x0E13, // L20 : 10.0 -> 3603
    0x0EC7, // L21 : 10.5 -> 3783
    0x0F7B, // L22 : 11.0 -> 3963
    0x102F, // L23 : 11.5 -> 4143
    0x10E3, // L24 : 12.0 -> 4323
};
static inline uint16_t TM_Incline_Level_Encode(uint16_t level)
{
    uint32_t raw = (uint32_t)level * TM_INCLINE_LEVEL_STEP_RAW;
    raw += TM_INCLINE_LEVEL_MIN_RAW;
    if (raw > TM_INCLINE_LEVEL_MAX_RAW)
    {
        raw = TM_INCLINE_LEVEL_MAX_RAW;
    }
    return (uint16_t)(0x8000U | raw);
}

static const uint16_t TM_Incline_Level_Zero = (uint16_t)(0x8000U | TM_INCLINE_LEVEL_MIN_RAW);

#define WORKOUT_LEVEL_MIN (0)                 // 最低等级
#define WORKOUT_LEVEL_MAX (20)                // 最高等级（占位，后续按实际调整）
#define WORKOUT_DEMO_AUTO_EXIT_MS (30 * 1000) // 演示场景自动退出时长
#define WORKOUT_UI_REFRESH_US (200 * 1000)    // UI 刷新节流，减少 LVGL 压力

/** @brief 组件全局变量*/
const static char *TAG = "ConsoleAPP_Workout";
extern bool isGoStart;
// 需要用到的变量
uint32_t go_speed_value = 0;
uint32_t go_incline_value = 0;
uint32_t go_heart_rate_value = 0;
uint32_t go_watts_value = 0;
uint32_t go_calories_value = 0;
uint32_t go_step_value = 0;

bool Motor_Start = false;
uint16_t Motor_RPM = 0;
uint16_t Incline_Set = 0;
uint8_t Speed_Level = 0;
uint8_t Incline_Level = 0;

static int64_t s_sim_last_us = 0;
static float s_sim_calories_acc = 0.0f;
static float s_sim_steps_acc = 0.0f;
static float s_sim_speed_kph = 4.0f;
static float s_sim_speed_dir = 1.0f;
static float s_sim_incline_level = 1.0f;
static float s_sim_incline_dir = 1.0f;

uint8_t Keypad_Code_Get(void);
static void workout_simulate_data(void);
static void workout_screen_refresh(void);
static void workout_timer_reset(uint32_t *elapsed_s, int64_t *last_us, bool *running);
static void workout_timer_pause(int64_t *last_us, bool *running);
static void workout_timer_resume(int64_t *last_us, bool *running);
static void workout_timer_update(uint32_t *elapsed_s, int64_t *last_us, uint32_t *last_display_s, bool running);
static void workout_send_speed(uint16_t motor_rpm);
static void workout_send_incline(uint32_t incline_set);
static void workout_reset_values(void);
static void workout_reset_simulation(void);

typedef enum
{
    WORKOUT_STATE_IDLE    = 0,
    WORKOUT_STATE_RUNNING ,
    WORKOUT_STATE_PAUSED,
    WORKOUT_STATE_RESUME,
    WORKOUT_STATE_STOP,
    WORKOUT_STATE_SUMMARY,
    WORKOUT_STATE_QUIT,
} workout_state_t;

/**
 * @brief Console APP Workout 演示流程
 * @note  - 加载 GO_START 界面（可选倒计时）
 *        - 支持 START/STOP 以及速度/坡度调节，无按键时仍可演示自动退出
 * @return 下一阶段枚举值
 */
uint8_t ConsoleAPP_Workout_Demo(void)
{
    ESP_LOGI(TAG, "SCREEN_ID_GO_START_SCREEN"); // 打印进入 workout 页面日志
    uint8_t Output = DEMO_NA;                     // 默认输出状态
    // 先切屏
    TFT_Display_Change_Page(Go_Start_Screen);
    TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", WORKOUT_AUDIO, true); // 运动语音播报
    uint32_t elapsed_s = 0;                                          // 已运行秒数
    uint32_t last_display_s = UINT32_MAX;                            // 上次显示秒数
    int64_t last_timer_us = 0;                                       // 上次计时更新点
    bool timer_running = true;                                       // 计时器运行标志
    workout_state_t state = WORKOUT_STATE_IDLE;                    // 初始状态为运行
    int64_t last_ui_us = 0;                                          // 上次 UI 刷新时间
    uint8_t key_code = KF_NA;                                        // 当前按键值
    workout_timer_reset(&elapsed_s, &last_timer_us, &timer_running); // 初始化计时器
    last_display_s = UINT32_MAX;                                     // 强制首帧刷新
    workout_timer_pause(&last_timer_us, &timer_running);             // 初始暂停计时

    workout_reset_values();                                      // 重置 UI 与电机状态
    workout_reset_simulation();                                  // 重置模拟数据
    LCB_TM_Poll_Enable(true);                                    // 进入 workout 后开始轮询 RPM/Incline                  // 上电后等待 1s 再发送初始化指令
    // LCB_Start_Init_Send();                                       // 初始化已由 TM 服务线程完成
    ESP_LOGI(TAG, "safe key = %d", gpio_get_level(GPIO_NUM_36)); // 打印进入 workout 页面日志;

    // 进入时默认先停在 0 档，等待 START；如果是 quick start，则下面会立刻走 START 流程
    Speed_Level = 0;
    Incline_Level = 0;
    Motor_RPM = TM_Speed_Level_Table[Speed_Level];       // 初始化转速
    Incline_Set = TM_Incline_Level_Encode(Incline_Level); // 初始化坡度
    workout_send_speed(Motor_RPM);                       // 下发启动速度
    workout_send_incline(Incline_Set);                   // 下发初始坡度

    while (Output == DEMO_NA) // 主循环等待退出
    {
        // key_code = ConsoleAPP_GetKey(); //物理按键到后换成物理按键
        key_code = Keypad_Code_Get();
        // quick start：只注入一次 START
        if(isGoStart == true)
        {
            isGoStart = false;
            key_code = KF_START;
            ESP_LOGI(TAG, "quick start");
        }
        switch (key_code) // 按键驱动状态机
        {
        case KF_BACK:
            // break;
        case KF_STOP:
        {
            // 停止流程：复位电机/坡度/计时并进入总结页
            Speed_Level = 0;
            Incline_Level = 0;
            Motor_RPM = TM_Speed_Level_Table[Speed_Level];                                             // 转速清零
            Incline_Set = TM_Incline_Level_Encode(Incline_Level);                                       // 坡度复位
            TFT_GO_Start_Screen_Rstart();                                                              // 恢复 GO UI
            workout_send_speed(Motor_RPM);                                                                     // 停止电机
            workout_send_incline(Incline_Set);                                                         // 坡度复位
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", STOP_WORKOUT_COMPLETE_AUDIO, true); // 语音播报                                                      // 等待语音起播
            workout_timer_reset(&elapsed_s, &last_timer_us, &timer_running); // 计时清零
            last_display_s = UINT32_MAX;                                     // 强制首帧刷新
            workout_timer_pause(&last_timer_us, &timer_running);             // 暂停计时
           
            if(state == WORKOUT_STATE_SUMMARY)
            {
                state = WORKOUT_STATE_QUIT;
                ESP_LOGI(TAG, "Go to WORKOUT_STATE_QUIT"); // 打印总结页日志
                break;
            }
            
            // 重置模拟数据
            state = WORKOUT_STATE_SUMMARY;
            TFT_Display_Change_Page(Summary_Screen);
            // TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", STOP_WORKOUT_COMPLETE_AUDIO, false); // 语音播报
            ESP_LOGI(TAG, "Summary_Screen");
            // 总结页面展示，固定2s后退出到home
            vTaskDelay(pdMS_TO_TICKS(2 * 1000));
            Output = DEMO_HOME;
            ESP_LOGI(TAG, "GO TO DEMO_HOME");
            break;
        }

        case KF_ENTER:
        case KF_START:
        {
            // 初次启动：下发档位目标并开始计时
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", START_AUDIO, true); // 语音播报
            TFT_Display_Change_Page(Start_Count_Number_Screen);                                            // 等待语音起播
            TFT_Start_Count_Number_Screen_Countdown(); // 播放倒计时动画
            TFT_Display_Change_Page(Go_Start_Screen);                                       // 恢复 GO 页面
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", GO_AUDIO, false); // 语音播报
            Speed_Level = 1;
            Incline_Level = 0;
            Motor_RPM = TM_Speed_Level_Table[Speed_Level];       // 初始化转速
            Incline_Set = TM_Incline_Level_Encode(Incline_Level); // 初始化坡度
            workout_send_speed(Motor_RPM);                       // 下发启动速度
            workout_send_incline(Incline_Set);                   // 下发初始坡度
            workout_timer_resume(&last_timer_us, &timer_running); // 恢复计时
            state = WORKOUT_STATE_RUNNING;                        // 切换到运行状态
            break;
        }
        case KF_FAST:
        {
            // 速度档位上调
            if (Speed_Level + 1 < TM_SPEED_LEVELS)
            {
                Speed_Level++;
            }
            Motor_RPM = TM_Speed_Level_Table[Speed_Level];
            workout_send_speed(Motor_RPM);                                             // 下发电机指令
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", SPEED_AUDIO, true); // 语音播报                                         // 等待语音起播
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", UP_AUDIO, false);    // 语音播报
                                                       // 等待语音起播
            break;
        }
        case KF_SLOW:
        {
            // 速度档位下调
            if (Speed_Level > 1)
            {
                Speed_Level--;
            }
            Motor_RPM = TM_Speed_Level_Table[Speed_Level];
            workout_send_speed(Motor_RPM);                                             // 下发电机指令
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", SPEED_AUDIO, true); // 语音播报                                      // 等待语音起播
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", DOWN_AUDIO, false);  // 语音播报
            break;
        }
        case KF_UP:
        {
            // 坡度档位上调
            if (Incline_Level + 1 < TM_INCLINE_LEVELS)
            {
                Incline_Level++;
            }
            Incline_Set = TM_Incline_Level_Encode(Incline_Level);
            workout_send_incline(Incline_Set);                                           // 下发坡度指令
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", INCLINE_AUDIO, true); // 语音播报                                         // 等待语音起播
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", UP_AUDIO, false);      // 语音播报
            break;
        }
        case KF_DOWN:
        {
            // 坡度档位下调
            if (Incline_Level > 0)
            {
                Incline_Level--;
            }
            Incline_Set = TM_Incline_Level_Encode(Incline_Level);
            workout_send_incline(Incline_Set);                                           // 下发坡度指令
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", INCLINE_AUDIO, true); // 语音播报                                           // 等待语音起播
            TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", DOWN_AUDIO, false);    // 语音播报
            break;
        }
        case KF_PAUSE:
        {
            if (state == WORKOUT_STATE_RUNNING) // 运行中进入暂停
            {
                // 暂停：速度清零但保留档位，便于恢复
                workout_send_speed(0);                                                     // 停止电机
                TFT_GO_Start_Screen_Stop();                                                // 显示暂停 UI
                workout_timer_pause(&last_timer_us, &timer_running);                       // 暂停计时
                TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", PAUSE_AUDIO, true); // 语音播报
                state = WORKOUT_STATE_PAUSED;                                              // 切换到暂停状态
            }
            else if (state == WORKOUT_STATE_PAUSED) // 暂停中恢复
            {
                // 继续：恢复电机与计时
                workout_send_speed(Motor_RPM);                                              // 恢复电机
                TFT_GO_Start_Screen_Rstart();                                               // 恢复 GO UI
                workout_timer_resume(&last_timer_us, &timer_running);                       // 恢复计时                                          // 强制首帧刷新时间
                TFT_AUDIO_Player_Play_From_File(MOUNT_POINT "/pcm/%04d.pcm", RESUME_AUDIO, true); // 语音播报
                state = WORKOUT_STATE_RUNNING;                                              // 切换到运行状态
            }
            break;
        }
        default:
            break;
        }
        workout_timer_update(&elapsed_s, &last_timer_us, &last_display_s, timer_running);
   
        if (state == WORKOUT_STATE_RUNNING)
        {
            const int64_t now_us = esp_timer_get_time();
            // UI 刷新节流，避免 LVGL 压力过大
            if ((now_us - last_ui_us) >= WORKOUT_UI_REFRESH_US)
            {
                last_ui_us = now_us;
                workout_simulate_data();
                workout_screen_refresh();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50)); // 小睡，减轻 CPU 压力
    }
    
    LCB_TM_Poll_Enable(false); // 退出 workout 停止轮询
    state = WORKOUT_STATE_IDLE;
    Motor_RPM = 0;
    workout_send_speed(Motor_RPM);         
    Incline_Set = TM_Incline_Level_Zero;
    workout_send_incline(Incline_Set);    
    workout_reset_values();
    workout_reset_simulation();
    workout_timer_reset(&elapsed_s, &last_timer_us, &timer_running);
    last_display_s = UINT32_MAX;
    isGoStart = false;
    workout_screen_refresh();
    return Output; // 返回下一状态
}

// 生成模拟数据：速度、心率、瓦特、卡路里、步数
static void workout_simulate_data(void)
{
    go_speed_value = Speed_Level;
    go_incline_value = Incline_Level;
    go_heart_rate_value = 0;
    go_watts_value = 0;
    go_calories_value = 0;    
    go_step_value = 0;
}

// 刷新 GO 页面 UI（仅在值变化时更新）
static void workout_screen_refresh(void)
{
    static uint32_t last_speed = UINT32_MAX;    // 上次速度
    static uint32_t last_incline = UINT32_MAX;  // 上次坡度
    static uint32_t last_hr = UINT32_MAX;       // 上次心率
    static uint32_t last_watts = UINT32_MAX;    // 上次瓦特
    static uint32_t last_calories = UINT32_MAX; // 上次卡路里
    static uint32_t last_step = UINT32_MAX;     // 上次步数

    uint16_t step_display = (go_step_value > UINT16_MAX) ? UINT16_MAX : (uint16_t)go_step_value; // 步数显示值

    if (go_speed_value != last_speed) // 速度变化才更新
    {
        last_speed = go_speed_value;                          // 记录新值
        TFT_GO_Start_Screen_Speed_Set((float)go_speed_value/2); // 刷新速度
    }
    if (go_incline_value != last_incline) // 坡度变化才更新
    {
        last_incline = go_incline_value;                          // 记录新值
        TFT_GO_Start_Screen_Incline_Set((float)go_incline_value / 10.0f); // 刷新坡度
    }
    if (go_heart_rate_value != last_hr) // 心率变化才更新
    {
        last_hr = go_heart_rate_value;                                   // 记录新值
        TFT_GO_Start_Screen_HeartRate_Set((uint8_t)go_heart_rate_value); // 刷新心率
    }
    if (go_watts_value != last_watts) // 瓦特变化才更新
    {
        last_watts = go_watts_value;                            // 记录新值
        TFT_GO_Start_Screen_Watt_Set((uint16_t)go_watts_value); // 刷新瓦特
    }
    if (go_calories_value != last_calories) // 卡路里变化才更新
    {
        last_calories = go_calories_value;                            // 记录新值
        go_calories_value = 0;
        TFT_GO_Start_Screen_Calorie_Set((uint16_t)go_calories_value); // 刷新卡路里
    }
    if ((uint32_t)step_display != last_step) // 步数变化才更新
    {
        last_step = step_display;                   // 记录新值
        TFT_GO_Start_Screen_Step_Set(step_display); // 刷新步数
    }
}

// 计时复位：清零计时并刷新显示
static void workout_timer_reset(uint32_t *elapsed_s, int64_t *last_us, bool *running)
{
    *elapsed_s = 0;                     // 清空累计秒数
    *last_us = esp_timer_get_time();    // 记录当前时间
    *running = true;                    // 设置为运行态
    TFT_GO_Start_Screen_Time_Set(0, 0); // 刷新时间显示
}

// 计时暂停：停止累加
static void workout_timer_pause(int64_t *last_us, bool *running)
{
    *running = false;                // 标记暂停
    *last_us = esp_timer_get_time(); // 记录暂停时刻
}

// 计时恢复：重新开始累加
static void workout_timer_resume(int64_t *last_us, bool *running)
{
    *running = true;                 // 标记运行
    *last_us = esp_timer_get_time(); // 记录恢复时刻
}

// 计时更新：按秒更新显示
static void workout_timer_update(uint32_t *elapsed_s, int64_t *last_us, uint32_t *last_display_s, bool running)
{
    const int64_t now_us = esp_timer_get_time(); // 获取当前时间
    if (!running)                                // 暂停时不累加
    {
        *last_us = now_us; // 更新时间基准
        return;            // 直接返回
    }

    if (*last_us == 0) // 异常保护
    {
        *last_us = now_us; // 修正基准
        return;            // 直接返回
    }

    if (*last_display_s == UINT32_MAX) // 首帧强制刷新
    {
        uint8_t minutes = (uint8_t)((*elapsed_s) / 60);
        uint8_t seconds = (uint8_t)((*elapsed_s) % 60);
        TFT_GO_Start_Screen_Time_Set(minutes, seconds);
        *last_display_s = *elapsed_s;
    }

    int64_t delta_us = now_us - *last_us; // 计算时间差
    if (delta_us < 1000000)               // 未满 1 秒不更新
    {
        return; // 直接返回
    }

    uint32_t inc = (uint32_t)(delta_us / 1000000); // 计算增加的秒数
    *elapsed_s += inc;                             // 累加秒数
    *last_us += (int64_t)inc * 1000000;            // 修正基准时间

    if (*elapsed_s != *last_display_s) // 秒数变化才刷新
    {
        *last_display_s = *elapsed_s;                   // 记录已显示的秒数
        uint8_t minutes = (uint8_t)((*elapsed_s) / 60); // 计算分钟
        uint8_t seconds = (uint8_t)((*elapsed_s) % 60); // 计算秒
        TFT_GO_Start_Screen_Time_Set(minutes, seconds); // 刷新时间显示
    }
}

// 下发电机指令
static void workout_send_speed(uint16_t motor_rpm)
{
    // 速度下发：直接使用 TM 目标转速命令
    LCB_Command_Send_TM(TM_CMD_SET_MOTOR_RPM, motor_rpm); // 下发电机转速
    LCB_HAL_UART_RX_Process_Task();                       // 触发 UART 发送流程
}

static void workout_send_incline(uint32_t incline_set)
{
    // 坡度下发：使用档位表对应的目标值
    LCB_Command_Send_TM(TM_CMD_SET_INCLINE_LEVEL, (uint16_t)incline_set); // 下发目标坡度（0.1 度）
    // 注意：当前使用固定档位表，需实机确认档位与坡度对应关系
    LCB_HAL_UART_RX_Process_Task(); // 触发 UART 发送流程
}

// 清空 UI 显示值与电机状态
static void workout_reset_values(void)
{
    // motor
    Speed_Level = 0;
    Incline_Level = 0;
    Motor_RPM = TM_Speed_Level_Table[Speed_Level];       // 转速清零
    Incline_Set = TM_Incline_Level_Encode(Incline_Level); // 坡度复位

    // lvgl ui
    go_speed_value = 0;      // 速度清零
    go_incline_value = 0;    // 坡度清零
    go_heart_rate_value = 0; // 心率清零
    go_watts_value = 0;      // 瓦特清零
    go_calories_value = 0;   // 卡路里清零
    go_step_value = 0;       // 步数清零
}

// 清空模拟累积值
static void workout_reset_simulation(void)
{
    s_sim_last_us = 0;         // 清空时间基准
    s_sim_calories_acc = 0.0f; // 清空卡路里累积
    s_sim_steps_acc = 0.0f;    // 清空步数累积
    s_sim_speed_kph = 4.0f;
    s_sim_speed_dir = 1.0f;
    s_sim_incline_level = 1.0f;
    s_sim_incline_dir = 1.0f;
}
