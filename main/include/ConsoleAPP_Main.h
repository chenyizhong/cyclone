#pragma once

#include "Common.h"
#include "GUI.h"


#include <dirent.h>


enum DemoAPP_Main_Stage_e
{
    DEMO_NA = 0xFF,
    DEMO_INIT = 0,
    DEMO_HOME = 1,
    DEMO_WORKOUT,
    DEMO_VIDEO,
    DEMO_LANDMARK,
    DEMO_OTA,
    DEMO_MAX,
};

void ConsoleAPP_Main(void);




