#pragma once


#include "ConsoleAPP_Main.h"
#include "System_Config.h"
#include "ui.h"
#include "GUI.h"
#include "System_.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "TFT_Audio_Player.h"
#include "sdcardDrv.h"
#include "MediaPlayer.h"
#include "TFT_AVI_Player.h"
// #include "ConsoleKey.h"
#include "usb_ota_helper.h"
#include "lcb.h" 
#include "Keypad_ATCMD_Parse_String.h"
#include "Keypad.h" 
#include "SubBoard_HAL.h" 
#include "Dispaly_Set_UI.h" // 操作lvgl 的界面

// #include "sdkconfig.h" // 方便vscode看宏定义

#define Harware_Version "H1.00"
#define Firmware_Version "F1.00"

uint8_t ConsoleAPP_Initial(void);
uint8_t ConsoleAPP_Home_Demo(void);
uint8_t ConsoleAPP_Workout_Demo(void);
uint8_t ConsoleAPP_Video_Demo(void);
uint8_t ConsoleAPP_Landmark_Demo(void);
uint8_t ConsoleAPP_OTA_Demo(void);
