# 主程序源文件列表
file(GLOB_RECURSE SOURCES
      "${CMAKE_CURRENT_SOURCE_DIR}/main.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/ConsoleAPP_Main.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/ConsoleAPP/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/rtc_ht1381/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/Media/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/lvgl_ui/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/System/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/Config/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/ConsoleInput/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/usbOTA/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/lcb/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/SDCard/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/display/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/display/c/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/display/lvgl/*.c"
      
  )
  
# 主程序源文件列表
  idf_component_register(
                          SRCS ${SOURCES}
                          INCLUDE_DIRS "." "Config"
                          REQUIRES 
                            # core.usb_host
                            spi_flash
                            esp_timer
                            esp_psram
                            nvs_flash
                            soc
                            esp_hw_support
                            esp_event
                            esp_rom
                            usb
                            fatfs
                            lvgl
                            esp_msc_ota
                            esp_driver_ledc 
                            esp_driver_uart
                            esp_driver_sdio
                            esp_driver_sdmmc
                            esp_driver_i2c
                            esp_driver_i2s 
                            esp_driver_jpeg
                            esp_driver_gpio 
                            esp_lvgl_adapter
                            core.keypad
                            core.subboard
                            esp_codec_dev
                            driver
                            WHOLE_ARCHIVE
                          INCLUDE_DIRS 
                          ${UI_INCLUDE_DIRS}
                          "./include"
                          "./Config"
                          "./Media"
                          "./lvgl_ui"
                          "./System"
                          "./ConsoleInput"
                          "./usbOTA"
                          "./lcb"
                          "./SDCard"
                        )

#littlefs_create_partition_image(storage ../storage FLASH_IN_PROJECT)
