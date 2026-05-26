#include "TFT_Audio_Player.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "esp_heap_caps.h"
#include "freertos/queue.h"

#define USER_FRAME_SIZE     (1024*2)    //指定每一包的播放长度
#define PCM_FILE_PATH_MAX   128         //PCM 文件路径最大长度
#define TFT_AUDIO_PLAYER_QUEUE_LEN 8    // 播放队列长度

// 音频播放信息结构体
typedef struct 
{
    uint8_t *PCM_Start;      // PCM 数据起始指针
    size_t PCM_Size;               // PCM 数据大小
    uint8_t PCM_ID;                // PCM ID
} TFT_AUDIO_Player_PCM_Info_t;

typedef struct
{
    char filepath_fmt[PCM_FILE_PATH_MAX];
    Audio_PCM_e pcm_id;
} TFT_AUDIO_Player_Request_t;

// 全局变量
static Audio_Play_Volume_Level_e Audio_Play_Volume_Level = PCM_VOLUME_MIDDLE; // 音频播放音量等级,默认中等
static uint8_t Audio_Play_Volume_Array[4] = {0, 33, 66, 100}; // 音频播放音量等级数组,0-100

static QueueHandle_t TFT_AUDIO_Player_Request_Queue = NULL;
static portMUX_TYPE TFT_AUDIO_Player_Force_Lock = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t TFT_AUDIO_Player_Force_Seq = 0;
static const char *TAG = "TFT_AUDIO_Player";

static void TFT_AUDIO_Player_Clear_Queue(void)
{
    TFT_AUDIO_Player_Request_t dump;
    while (xQueueReceive(TFT_AUDIO_Player_Request_Queue, &dump, 0) == pdTRUE) {
    }
}

static void TFT_AUDIO_Player_Force_Seq_Bump(void)
{
    taskENTER_CRITICAL(&TFT_AUDIO_Player_Force_Lock);
    TFT_AUDIO_Player_Force_Seq++;
    taskEXIT_CRITICAL(&TFT_AUDIO_Player_Force_Lock);
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 PCM 播放器初始化音频通道
 * @param       NA
 * @return      esp_err_t 错误码
 * @exception   ESP_ERROR_CHECK 检查错误
 * @property    核心组件 PCM 播放器初始化音频通道
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t TFT_AUDIO_Player_Process_Init(void)
{
    esp_err_t ret = ESP_OK;
    // do nothing
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 PCM 播放器播放 PCM 数据
 * @param       data PCM 数据指针
 * @param       size PCM 数据大小
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 PCM 播放器播放 PCM 数据
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t TFT_AUDIO_Player_Process_Play(const uint8_t *data, size_t size)
{
    esp_err_t ret = ESP_OK;
    size_t bytes_write = 0;
    
    if (data == NULL || size == 0) {
        ESP_LOGE(TAG, "Invalid data pointer or size: data=%p, size=%zu", data, size);
        return ESP_ERR_INVALID_ARG;
    }
    ret = Codec_Driver_I2S_Write(data, size, &bytes_write, 1000);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2S_Driver_Write failed, ret: 0x%x", ret);
        return ret;
    }
    return ret;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 PCM 播放器关闭
 * @param       NA
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 PCM 播放器关闭
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t TFT_AUDIO_Player_Process_Close(void)
{
    esp_err_t ret = ESP_OK;
    // ret = I2S_Driver_TX_Disable();
    // if (ret != ESP_OK)
    // {
    //     ESP_LOGE(TAG, "i2s_channel_disable failed");
    //     return ret;
    // }
    return ESP_OK;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 PCM 播放器从文件系统读取 PCM 数据到内存
 * @param       filepath PCM 文件路径
 * @param       data_ptr 输出的数据指针（需要调用者释放）
 * @param       data_size 输出的数据大小
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 PCM 播放器从文件系统读取 PCM 数据到内存
—————————————————————————————————————————————————————————————————————————————————*/
static esp_err_t TFT_AUDIO_Player_Process_Load_PCM_FromFile(const char *filepath, uint8_t **data_ptr, size_t *data_size)
{
    FILE *fp = fopen(filepath, "rb");
    if (fp == NULL) {
        ESP_LOGE(TAG, "Failed to open PCM file: %s", filepath);
        return ESP_FAIL;
    }

    // 获取文件大小
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (file_size <= 0) {
        ESP_LOGE(TAG, "Invalid file size: %" PRId32, (int32_t)file_size);
        fclose(fp);
        return ESP_FAIL;
    }

    // 优先从 PSRAM 分配内存（PCM 文件可能很大）
    uint8_t *buffer = (uint8_t *)heap_caps_malloc(file_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (buffer == NULL) {
        // 如果 PSRAM 分配失败，尝试从默认堆分配
        buffer = (uint8_t *)malloc(file_size);
    }
    if (buffer == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for PCM data (size: %ld bytes)", file_size);
        fclose(fp);
        return ESP_ERR_NO_MEM;
    }

    // 读取文件内容
    size_t read_size = fread(buffer, 1, file_size, fp);
    fclose(fp);

    if (read_size != (size_t)file_size) {
        ESP_LOGE(TAG, "Failed to read complete file, read: %zu, expected: %" PRId32, read_size, (int32_t)file_size);
        free(buffer);
        return ESP_FAIL;
    }

    *data_ptr = buffer;
    *data_size = file_size;
    ESP_LOGI(TAG, "Loaded PCM file: %s, size: %zu bytes", filepath, file_size);
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 PCM 播放器播放任务
 * @param       args 参数
 * @return      NA
 * @exception   NA
 * @property    核心组件 PCM 播放器播放 PCM 数据
—————————————————————————————————————————————————————————————————————————————————*/
static void TFT_AUDIO_Player_Play_Task(void *arg)
{
    esp_err_t ret = ESP_OK;
    unsigned long PCM_Frame_Index = 0;
    uint32_t force_seq_snapshot = 0;
    TFT_AUDIO_Player_Request_t request = {0};

    while (1)
    {     
        if (xQueueReceive(TFT_AUDIO_Player_Request_Queue, &request, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        force_seq_snapshot = TFT_AUDIO_Player_Force_Seq;

        char filepath_str[PCM_FILE_PATH_MAX];
        if(request.pcm_id != INVALID_AUDIO)
        {
            snprintf(filepath_str, sizeof(filepath_str), request.filepath_fmt, request.pcm_id);
        }
        else
        {
            memset(filepath_str, 0, sizeof(filepath_str));
            strncpy(filepath_str, request.filepath_fmt, sizeof(filepath_str) - 1);
        }

        TFT_AUDIO_Player_PCM_Info_t pcm_info = {0};
        ret = TFT_AUDIO_Player_Process_Load_PCM_FromFile(filepath_str, &pcm_info.PCM_Start, &pcm_info.PCM_Size);
        if (ret != ESP_OK || pcm_info.PCM_Start == NULL || pcm_info.PCM_Size == 0) 
        {
            ESP_LOGE(TAG, "Failed to load PCM file: %s or PCM data invalid", filepath_str);
            if (pcm_info.PCM_Start != NULL) {
                free(pcm_info.PCM_Start);
            }
            continue;
        }
        pcm_info.PCM_ID = request.pcm_id;

        if (force_seq_snapshot != TFT_AUDIO_Player_Force_Seq)
        {
            free(pcm_info.PCM_Start);
            continue;
        }

        ret = TFT_AUDIO_Player_Process_Init();
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "TFT_AUDIO_Player_Process_Init failed");
            free(pcm_info.PCM_Start);
            continue;
        }

        PCM_Frame_Index = 0;  // 重置播放索引
        while (PCM_Frame_Index < pcm_info.PCM_Size)
        {
            if (force_seq_snapshot != TFT_AUDIO_Player_Force_Seq)
            {
                ESP_LOGI(TAG, "Force request arrived, stop current playback");
                break;
            }

            // 计算本次播放的数据大小
            size_t remaining_size = pcm_info.PCM_Size - PCM_Frame_Index;
            size_t play_size = (remaining_size > USER_FRAME_SIZE) ? USER_FRAME_SIZE : remaining_size;
            
            // 播放数据
            ret = TFT_AUDIO_Player_Process_Play(&pcm_info.PCM_Start[PCM_Frame_Index], play_size);
            if (ret == ESP_OK)  // 播放成功，播放下一帧
            {
                PCM_Frame_Index += play_size;
            }
            else
            {
                ESP_LOGE(TAG, "Play failed, ret: 0x%x", ret);
                break;
            }
        }
        // 关闭音频通道
        ret = TFT_AUDIO_Player_Process_Close();
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "TFT_AUDIO_Player_Process_Close failed");
        }
        free(pcm_info.PCM_Start);
    }
    vTaskDelete(NULL);
}


/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器音量设置
 * @param basic_volume_Level 音量等级 如果是PCM_VOLUME_INVALID,则不设置
 * @param Headphone_volume_Level 耳机音量等级
 * @return NA
 * @exception NA
 * @property ：  PCM 播放器音量设置
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_Audio_Play_Volume_Level_Set(Audio_Play_Volume_Level_e basic_volume_Level, Audio_Play_Volume_Level_e Headphone_volume_Level)
{
    esp_err_t ret = ESP_OK;
    uint8_t basic_volume = 0xFF;
    uint8_t Headphone_volume = 0xFF;
    if(basic_volume_Level != PCM_VOLUME_INVALID)
    {
        basic_volume = Audio_Play_Volume_Array[basic_volume_Level];
    }
    if(Headphone_volume_Level != PCM_VOLUME_INVALID)
    {
        Headphone_volume = Audio_Play_Volume_Array[Headphone_volume_Level];
    }
    // 设置音量
    ret = Codec_Driver_Set_Volume(basic_volume, Headphone_volume);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "CODEC_Driver_Set_Volume failed");
        return ret;
    }
    return ESP_OK;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器静音设置
 * @param mute 静音状态
 * @return NA
 * @exception NA
 * @property ：  PCM 播放器静音设置
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_Audio_Play_Mute_Set(bool mute)
{
    esp_err_t ret = ESP_OK;
    ret = Codec_Driver_Set_Mute(mute);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "CODEC_Driver_Set_Mute failed");
        return ret;
    }
    return ESP_OK;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器音量读取
 * @param NA
 * @return 音量等级
 * @exception NA
 * @property ：  PCM 播放器音量读取
—————————————————————————————————————————————————————————————————————————————————*/
Audio_Play_Volume_Level_e Audio_Play_Volume_Level_Get(void)
{
    return Audio_Play_Volume_Level;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       播放 PCM 文件
 * @param       filepath 文件路径
 * @param       pcm_id PCM id
 * @return      NA
 * @property    创建任务播放 PCM 文件任，任，务务会一直运行直到文件播放结束。
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AUDIO_Player_Play_From_File(const char *filepath, Audio_PCM_e PCM_ID, bool force)
{
    if (filepath == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (TFT_AUDIO_Player_Request_Queue == NULL) {
        ESP_LOGE(TAG, "Audio queue not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    if (PCM_ID > INVALID_AUDIO)
    {
        ESP_LOGE(TAG, "Invalid PCM ID: % Need not snprintf" PRId32, (int32_t)PCM_ID);
    }

    TFT_AUDIO_Player_Request_t request = {0};
    strncpy(request.filepath_fmt, filepath, sizeof(request.filepath_fmt) - 1);
    request.pcm_id = PCM_ID;

    if (force) {
        TFT_AUDIO_Player_Clear_Queue();
        TFT_AUDIO_Player_Force_Seq_Bump();
        if (xQueueSendToFront(TFT_AUDIO_Player_Request_Queue, &request, 0) != pdTRUE) {
            ESP_LOGW(TAG, "Audio queue full, force request dropped");
            return ESP_ERR_NO_MEM;
        }
        return ESP_OK;
    }

    if (xQueueSendToBack(TFT_AUDIO_Player_Request_Queue, &request, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Audio queue full, request dropped");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

/** ——————————————————————————————————————————————————————————————————————————————
 * @brief 核心组件 PCM 播放器初始化音频驱动
 * 
 * @param codec_config CODEC 配置
 * @return esp_err_t ESP_OK 表示成功
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AUDIO_Player_Initial(Codec_Driver_Config_t codec_config)
{
    esp_err_t ret  = ESP_FAIL;
    ret = Codec_Driver_Init(&codec_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "CODEC codec init failed");
        Codec_Driver_Deinit();
        return ret;
    }
    
    TFT_AUDIO_Player_Request_Queue = xQueueCreate(TFT_AUDIO_PLAYER_QUEUE_LEN, sizeof(TFT_AUDIO_Player_Request_t));
    assert(TFT_AUDIO_Player_Request_Queue != NULL);
    xTaskCreate(TFT_AUDIO_Player_Play_Task, "TFT_AUDIO_Player_Play_Task", 4096+2048, NULL, 5, NULL);

    return ESP_OK;
}
/** ——————————————————————————————————————————————————————————————————————————————
 * @brief       核心组件 PCM 播放器反初始化音频驱动
 * 
 * @return      esp_err_t 错误码
 * @exception   NA
 * @property    核心组件 PCM 播放器反初始化音频驱动
—————————————————————————————————————————————————————————————————————————————————*/
esp_err_t TFT_AUDIO_Player_Deinitial(void)
{
    esp_err_t ret  = ESP_FAIL;
    ret = Codec_Driver_Deinit();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "CODEC codec deinit failed");
        return ret;
    }
    return ESP_OK;
}
