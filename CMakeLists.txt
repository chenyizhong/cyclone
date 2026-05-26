# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)
set(IDF_TARGET "esp32p4")
set(PROJECT_VERSION "F1.00")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.


if(CMAKE_HOST_APPLE)
    # Mac OS 路径配置
    set(EXTRA_COMPONENT_DIRS    
        #"/Users/Shared/Components/fwf_core_thirdparty/components/bt"
        #"/Users/Shared/Components/fwf_core_thirdparty/components/btstack"
        #"/Users/Shared/Components/core.system"
        #"/Users/Shared/Components/core.bt_thirdparty"
        #"/Users/Shared/Components/core.display"
        #"/Users/Shared/Components/core.automation"
        #"/Users/Shared/Components/core.usb_host"
        "/Users/Shared/Components/core.components_base"
        "/Users/Shared/Components/core.subboard"
        #"/Users/Shared/Components/core.heartrate"
        "/Users/Shared/Components/core.keypad"
        #"/Users/Shared/Components/core.lcb"
        #"/Users/Shared/Components/core.lowerboard"
        #"/Users/Shared/Components/core.media"
        #"/Users/Shared/Components/core.periphery"
        #"/Users/Shared/Components/core.workout"
        #"/Users/Shared/Components/core.data"
        #"/Users/Shared/Components/core.appconnection"
        #"/Users/Shared/Components/core.program"
        #"/Users/Shared/Components/core.ext_console"
        #"/Users/Shared/Components/core.ext_console/components"
        #"/Users/Shared/Components/core.lc_gui"

    )
elseif(CMAKE_HOST_WIN32) 
    # Windows 路径配置
    set(EXTRA_COMPONENT_DIRS
        "C:\\Shared\\Components\\fwf_core_thirdparty\\components\\bt"
        "C:\\Shared\\Components\\fwf_core_thirdparty\\components\\btstack"
    )
    file(REMOVE "${CMAKE_SOURCE_DIR}/version.txt")
    execute_process(
        COMMAND powershell -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/BuildVer.ps1" -version ${PROJECT_VERSION}
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
endif()

idf_build_set_property(MINIMAL_BUILD ON)
project(cyclone_demo)