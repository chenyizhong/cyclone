# Cyclone demo

出展用App

## 版本訊息

查看[版本歷史紀錄](VERSION.md)獲取詳細的版本更新訊息。

## Demo App功能說明
 - 音视频演示
 - 运动流程演示
 - 开机logo
 - 语音播报
## 目錄結構

```
UI/
├── .vscode/                            # VSCode配置文件
├── main/                               # 主文件夾
│   ├── CAN_protocol/                   # CAN Bus設置程序
│   ├── Config/                         # 配置文件
│   │   └── GUI_Config.c                # 核心組件gui配置文件
│   │   └── GUI_Config.h                # 核心組件gui配置頭文件
│   │   └── System_Config.c             # 系統配置文件
│   │   └── System_Config.h             # 系統配置頭文件
│   ├── ConsoleAPP/            # Demo流程文件
│   ├── include/               # 頭文件
│   ├── LVGL_UI/               # eez studio 的lvgl UI文件,当前美术资源占用将近10M+
│   ├── System/                # 部分移植的core.system
│   ├── usbOTA/                # 部分移植的core.usb_host，目前仅有usb u盘ota
│   ├── subboard/              # 部分移植的core.subboard 并且新增了商用cyclone的tinymcu功能与协议
│   ├── Media/                 # 音视频组件播放的使用，调用core.gui，todo 需将sd卡、U盘、ES8311 + I2S 配置初始化放在main的 Config和init
├── main.c                     # main主程序
├── ConsoleAPP_Main.c          # ConsoleAPP_Main主程序
├── storage/                   # 檔案資料夾
│   ├── data/                  # 存放外部檔案位置，如开机动画
├── CMakeLists.txt             # CMake構建配置
├── partitions_32M             # partition配置區
├── .gitignore                 # Git忽略配置
├── README.md                  # 本文檔
└── VERSION.md                 # 版本歷史
```

## Demo APP的軟件流程圖

## 依賴核心組件
- [core.gui](https://bitbucket.org/johnsonhealthtech/core.gui/commits/branch/Support_P4)

## 配置說明
主要配置項在 main/Config/ 目錄下：

 - GUI_Config.c/.h - 選擇与配置
 - System_Config.c/.h

## sdkconfig

- Component config LVGL configuration Font Usage - 勾选 Enable Montserrat 14-48
- Serial flasher config Size 32MB
- ESP PSRAM 勾选
- CONFIG_IDF_EXPERIMENTAL_FEATURES 勾选
- [结合 LVGL的sd卡解决方案](https://github.com/espressif/esp-adf/blob/master/examples/display/dual_eyes/doc/storage_use.md) ， 支持长文件名到堆勾选,
- Memory Settings Malloc functions source 选标准C分配，否则默认内置lvgl实现不会使用大片的PSRAM内存
- idf 6.0 v1.3的chip仅支持360mhz主频

## sd卡文件目录
- /sdcard/pcm/nnmm.pcm 语音播报
- /sdcard/output_800x1280.avi demo视频


## 許可證

Copyright © 2025 Johnson Health Tech. All rights reserved.

