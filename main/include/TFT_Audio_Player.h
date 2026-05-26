#ifndef _TFT_AUDIO_PLAYER_H_
#define _TFT_AUDIO_PLAYER_H_

#include "esp_err.h"
#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "codec_driver.h"

#include "esp_codec_dev.h"

typedef enum
{
    ZERO_AUDIO,                   // 音频 :zero
    ONE_AUDIO,                    // 音频 :one
    TWO_AUDIO,                    // 音频 :two
    THREE_AUDIO,                  // 音频 :three
    FOUR_AUDIO,                   // 音频 :four
    FIVE_AUDIO,                   // 音频 :five
    SIX_AUDIO,                    // 音频 :six
    SEVEN_AUDIO,                  // 音频 :seven
    EIGHT_AUDIO,                  // 音频 :eight
    NINE_AUDIO,                   // 音频 :nine
    TEN_AUDIO,                    // 音频 :ten
    ELEVEN_AUDIO,                 // 音频 :eleven
    TWELVE_AUDIO,                 // 音频 :twelve
    THIRTEEN_AUDIO,               // 音频 :thirteen
    FOURTEEN_AUDIO,               // 音频 :fourteen
    FIFTEEN_AUDIO,                // 音频 :fifteen
    SIXTEEN_AUDIO,                // 音频 :sixteen
    SEVENTEEN_AUDIO,              // 音频 :seventeen
    EIGHTEEN_AUDIO,               // 音频 :eighteen
    NINETEEN_AUDIO,               // 音频 :nineteen
    TWENTY_AUDIO,                 // 音频 :twenty
    THIRTY_AUDIO,                 // 音频 :thirty
    FORTY_AUDIO,                  // 音频 :forty
    FIFTY_AUDIO,                  // 音频 :fifty
    SIXTY_AUDIO,                  // 音频 :sixty
    SEVENTY_AUDIO,                // 音频 :seventy
    EIGHTY_AUDIO,                 // 音频 :eighty
    NINETY_AUDIO,                 // 音频 :ninety
    HUNDRED_AUDIO,                // 音频 :hundred
    POINT_AUDIO,                  // 音频 :point
    INCLINE_AUDIO,                // 音频 :incline
    MILES_AUDIO,                  // 音频 :miles
    KILOMETERS_AUDIO,             // 音频 :kilometers
    PER_AUDIO,                    // 音频 :per
    HOURS_AUDIO,                  // 音频 :hours
    MINUTES_AUDIO,                // 音频 :minutes
    SPEED_AUDIO,                  // 音频 :speed
    RESISTANCE_AUDIO,             // 音频 :resistance
    LEVEL_AUDIO,                  // 音频 :level
    TIME_AUDIO,                   // 音频 :time
    ELAPSED_AUDIO,                // 音频 :elapsed
    REMAINING_AUDIO,              // 音频 :remaining
    PROFILE_AUDIO,                // 音频 :profile
    TRACK_AUDIO,                  // 音频 :track
    HEART_RATE_AUDIO,             // 音频 :heart rate
    CALORIES_AUDIO,               // 音频 :calories
    WATTS_AUDIO,                  // 音频 :watts
    METS_AUDIO,                   // 音频 :mets
    DISTANCE_AUDIO,               // 音频 :distance
    PACE_AUDIO,                   // 音频 :pace
    UP_AUDIO,                     // 音频 :up
    DOWN_AUDIO,                   // 音频 :down
    WARNING_AUDIO,                // 音频 :warning Warning, risk of personal injury.....
    BUTTON_LOCATION_AUDIO,        // 音频 :button location  The go button is located in the....
    ACCESSIBILITY_OFF_AUDIO,      // 音频 :accessibility off
    SIMPLE_DISPLAY_MODE_AUDIO,    // 音频 :simple display mode
    // INVALID_0057_AUDIO,           // 音频 :invalid 0057
    // INVALID_0058_AUDIO,           // 音频 :invalid 0058
    // INVALID_0059_AUDIO,           // 音频 :invalid 0059
    CLOCK_AUDIO = 60,             // 音频 :clock
    AM_AUDIO,                     // 音频 :am
    PM_AUDIO,                     // 音频 :pm
    SPRINT_8_AUDIO,               // 音频 :sprint 8
    LANDMARKS_AUDIO,              // 音频 :landmarks
    WORKOUT_AUDIO,                // 音频 :workout
    SIGN_IN_AUDIO,                // 音频 :sign in
    GO_AUDIO,                     // 音频 :go
    PROGRAM_AUDIO,                // 音频 :program
    TRAINING_AUDIO,               // 音频 :training
    MANUAL_AUDIO,                 // 音频 :manual
    FAT_BURN_AUDIO,               // 音频 :fat burn
    ROLLING_HILLS_AUDIO,          // 音频 :rolling hills
    FIVE_K_AUDIO,                 // 音频 :5k
    TEN_K_AUDIO,                  // 音频 :10k
    INTERVALS_AUDIO,              // 音频 :intervals
    CONSTANT_WATTS_AUDIO,         // 音频 :constant watts
    GLUTES_AUDIO,                 // 音频 :glutes
    FITNESS_TEST_AUDIO,           // 音频 :fitness test
    GERKIN_AUDIO,                 // 音频 :gerkin
    COOPER_AUDIO,                 // 音频 :cooper
    STEPPER_FITNESS_TEST_AUDIO,   // 音频 :stepper fitness test
    ARMY_AUDIO,                   // 音频 :army
    NAVY_AUDIO,                   // 音频 :navy
    MARINE_AUDIO,                 // 音频 :marine
    AIR_FORCE_AUDIO,              // 音频 :air force
    PEB_AUDIO,                    // 音频 :peb
    WFI_AUDIO,                    // 音频 :wfi
    SUB_MAX_AUDIO,                // 音频 :sub-max
    CPAT_AUDIO,                   // 音频 :cpat
    BLUETOOTH_AUDIO,              // 音频 :bluetooth
    TARGET_AUDIO,                 // 音频 :target
    SECONDS_AUDIO,                // 音频 :seconds
    MPH_AUDIO,                    // 音频 :mph
    KPH_AUDIO,                    // 音频 :kph
    PERCENT_AUDIO,                // 音频 :percent
    START_AUDIO,                  // 音频 :start
    STOP_WORKOUT_COMPLETE_AUDIO,  // 音频 :stop workout complete
    PAUSE_AUDIO,                  // 音频 :pause
    LANGUAGE_AUDIO,               // 音频 :language
    DEVICE_AUDIO,                 // 音频 :device
    PAIRING_AUDIO,                // 音频 :pairing
    ENGAGE_360_AUDIO,             // 音频 :engage 360
    MARATHON_AUDIO,               // 音频 :marathon
    SUCCESS_AUDIO,                // 音频 :success
    FAIL_AUDIO,                   // 音频 :fail
    CHANNEL_AUDIO,                // 音频 :channel
    VOLUME_AUDIO,                 // 音频 :volume
    MUTED_AUDIO,                  // 音频 :muted
    UNMUTED_AUDIO,                // 音频 :unmuted
    WARM_UP_AUDIO,                // 音频 :warm up
    COOL_DOWN_AUDIO,              // 音频 :cool down
    SPRINT_AUDIO,                 // 音频 :sprint
    RECOVERY_AUDIO,               // 音频 :recovery
    ENTER_AUDIO,                  // 音频 :enter
    DELETE_AUDIO,                 // 音频 :delete/backspace
    DEFAULT_AUDIO,                // 音频 :default
    DIFFICULTY_AUDIO,             // 音频 :difficulty
    BEGINNER_AUDIO,               // 音频 :beginner
    INTERMEDIDATE_AUDIO,          // 音频 :intermediate
    ADVANCED_AUDIO,               // 音频 :advanced
    ELITE_AUDIO,                  // 音频 :elite
    RESUME_AUDIO,                 // 音频 :resume
    WEIGHT_AUDIO,                 // 音频 :weight
    HEIGHT_AUDIO,                 // 音频 :height
    AGE_AUDIO,                    // 音频 :age
    GENDER_AUDIO,                 // 音频 :gender
    MAX_LEVEL_AUDIO,              // 音频 :max level
    MIN_LEVEL_AUDIO,              // 音频 :min level
    BPM_AUDIO,                    // 音频 :bpm
    AVERAGE_AUDIO,                // 音频 :average
    LBS_AUDIO,                    // 音频 :lbs
    KILOGRAM_AUDIO,               // 音频 :kilogram
    YEARS_OLD_AUDIO,              // 音频 :years old
    ONE_HUNDRED_AUDIO,            // 音频 :one hundred
    TWO_HUNDRED_AUDIO,            // 音频 :two hundred
    THREE_HUNDRED_AUDIO,          // 音频 :three hundred
    FOUR_HUNDRED_AUDIO,           // 音频 :four hundred
    FIVE_HUNDRED_AUDIO,           // 音频 :five hundred
    SIX_HUNDRED_AUDIO,            // 音频 :six hundred
    SEVEN_HUNDRED_AUDIO,          // 音频 :seven hundred
    EIGHT_HUNDRED_AUDIO,          // 音频 :eight hundred
    NINE_HUNDRED_AUDIO,           // 音频 :nine hundred
    ONE_THOUSAND_AUDIO,           // 音频 :one thousand
    TWO_THUSAND_AUDIO,            // 音频 :two thousand
    THREE_THUSAND_AUDIO,          // 音频 :three thousand
    FOUR_THUSAND_AUDIO,           // 音频 :four thousand
    FIVE_THUSAND_AUDIO,           // 音频 :five thousand
    SIX_THUSAND_AUDIO,            // 音频 :six thousand
    SEVEN_THUSAND_AUDIO,          // 音频 :seven thousand
    EIGHT_THUSAND_AUDIO,          // 音频 :eight thousand
    NINE_THUSAND_AUDIO,           // 音频 :nine thousand
    CHESTER_AUDIO,                // 音频 :chester
    CURRENT_AUDIO,                // 音频 :current
    MONITOR_AUDIO,                // 音频 :monitor
    AUDIO_AUDIO,                  // 音频 :audio
    FTMS_AUDIO,                   // 音频 :ftms
    STEPS_AUDIO,                  // 音频 :steps
    FLOORS_AUDIO,                 // 音频 :floors
    PERCENTAGE_AUDIO,             // 音频 :percentage
    TOTAL_AUDIO,                  // 音频 :total
    PEAK_AUDIO,                   // 音频 :peak
    INFORMATION_AUDIO,            // 音频 :information
    BEST_AUDIO,                   // 音频 :best
    MAX_AUDIO,                    // 音频 :max
    DURATION_AUDIO,               // 音频 :duration
    SWEAT_SCORE_AUDIO,            // 音频 :sweat score
    RAMPING_UP_AUDIO,             // 音频 :ramping up
    GET_READY_AUDIO,              // 音频 :get ready
    SET_AUDIO,                    // 音频 :set
    CALENDAR_AUDIO,               // 音频 :calendar
    ASSIGNMENT_AUDIO,             // 音频 :assignment
    WEEK_AUDIO,                   // 音频 :week
    DATE_AUDIO,                   // 音频 :date
    DAILY_AUDIO,                  // 音频 :daily
    DESTINATION_AUDIO,            // 音频 :destination
    RPM_AUDIO,                    // 音频 :rpm
    SPM_AUDIO,                    // 音频 :spm
    INVALID_AUDIO,                // 音频 :invalid
} Audio_PCM_e;//注意voice_cues文件夹内没有0057~0059,播放时是按照枚举值找到对应的pcm文件的,如ZERO_AUDIO播放的即0000.pcm.

// Media_Tone_Source_e 音量等级
typedef enum
{
  PCM_VOLUME_OFF = 0,
  PCM_VOLUME_LOW ,
  PCM_VOLUME_MIDDLE ,
  PCM_VOLUME_HIGH ,
  PCM_VOLUME_INVALID,
}Audio_Play_Volume_Level_e;
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       播放 PCM 文件 
 * @param       filepath 文件路径
 * @param       pcm_id PCM id
 * @param       force true=清空队列并优先播放
 * @return      NA
 * @property    播放 PCM 文件
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AUDIO_Player_Play_From_File(const char *filepath, Audio_PCM_e PCM_ID, bool force);

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器静音设置
 * @param mute 静音状态
 * @return NA
 * @exception NA
 * @property ：  PCM 播放器静音设置
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_Audio_Play_Mute_Set(bool mute);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器音量设置
 * @param basic_volume_Level 音量等级
 * @param Headphone_volume_Level 耳机音量等级
 * @return NA
 * @exception NA
 * @property ：  PCM 播放器音量设置
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_Audio_Play_Volume_Level_Set(Audio_Play_Volume_Level_e basic_volume_Level, Audio_Play_Volume_Level_e Headphone_volume_Level);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器音量读取
 * @param NA
 * @return 音量等级
 * @exception NA
 * @property ：  PCM 播放器音量读取
—————————————————————————————————————————————————————————————————————————————————*/
Audio_Play_Volume_Level_e Audio_Play_Volume_Level_Get(void);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 初始化音频驱动
 * 
 * @param codec_config Codec 配置
 * @return esp_err_t ESP_OK 表示成功
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AUDIO_Player_Initial(Codec_Driver_Config_t codec_config);
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 反初始化音频驱动
 * 
 * @return NA
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AUDIO_Player_Deinitial(void);
#endif // _TFT_AUDIO_PLAYER_H_
