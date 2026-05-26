#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _objects_t {
    lv_obj_t *home_screen;
    lv_obj_t *landmarks_select_screen;
    lv_obj_t *go_start_screen;
    lv_obj_t *summary_screen;
    lv_obj_t *language_select_screen;
    lv_obj_t *programs_select_screen;
    lv_obj_t *fitness_test_select_screen;
    lv_obj_t *start_count_number_screen;
    lv_obj_t *time_set_screen;
    lv_obj_t *level_set_screen;
    lv_obj_t *weight_set_screen;
    lv_obj_t *height_set_screen;
    lv_obj_t *age_set_screen;
    lv_obj_t *heart_rate_set_screen;
    lv_obj_t *target_hr_screen;
    lv_obj_t *gender_set_screen;
    lv_obj_t *heart_rate_remind_screen;
    lv_obj_t *bt_pair_screen;
    lv_obj_t *bt_heart_rate_monitor_screen;
    lv_obj_t *bt_searching_screen;
    lv_obj_t *usb_updata_progress_screen;
    lv_obj_t *obj0;
    lv_obj_t *obj1;
    lv_obj_t *obj2;
    lv_obj_t *obj3;
    lv_obj_t *obj4;
    lv_obj_t *obj5;
    lv_obj_t *obj6;
    lv_obj_t *obj7;
    lv_obj_t *obj8;
    lv_obj_t *obj9;
    lv_obj_t *obj10;
    lv_obj_t *obj11;
    lv_obj_t *landmarks_select_left_up_arrow;
    lv_obj_t *landmarks_select_right_up_arrow;
    lv_obj_t *obj12;
    lv_obj_t *obj13;
    lv_obj_t *landmarks_select_left_down_arrow;
    lv_obj_t *landmarks_select_right_down_arrow;
    lv_obj_t *obj14;
    lv_obj_t *landmarks_img;
    lv_obj_t *landmarks_name;
    lv_obj_t *landmarks_floors;
    lv_obj_t *go_main_panel;
    lv_obj_t *obj15;
    lv_obj_t *go_incline_value;
    lv_obj_t *go_speed_value;
    lv_obj_t *obj16;
    lv_obj_t *obj17;
    lv_obj_t *obj18;
    lv_obj_t *go_watts_value;
    lv_obj_t *go_heart_rate_value;
    lv_obj_t *obj19;
    lv_obj_t *go_step_value;
    lv_obj_t *go_calories_value;
    lv_obj_t *obj20;
    lv_obj_t *go_speed_time;
    lv_obj_t *go_paused;
    lv_obj_t *obj21;
    lv_obj_t *obj22;
    lv_obj_t *obj23;
    lv_obj_t *obj24;
    lv_obj_t *summary_right_up_arrow;
    lv_obj_t *summary_left_up_arrow;
    lv_obj_t *summary_label_value_1;
    lv_obj_t *summary_label_info_1;
    lv_obj_t *obj25;
    lv_obj_t *summary_label_value_2;
    lv_obj_t *summary_label_info_2;
    lv_obj_t *obj26;
    lv_obj_t *summary_left_down_arrow;
    lv_obj_t *summary_right_down_arrow;
    lv_obj_t *summary_label_value_3;
    lv_obj_t *summary_label_info_3;
    lv_obj_t *obj27;
    lv_obj_t *obj28;
    lv_obj_t *obj29;
    lv_obj_t *language_select_left_up_arrow;
    lv_obj_t *language_select_right_up_arrow;
    lv_obj_t *obj30;
    lv_obj_t *obj31;
    lv_obj_t *language_select_left_down_arrow;
    lv_obj_t *language_select_right_down_arrow;
    lv_obj_t *language_select_roller;
    lv_obj_t *obj32;
    lv_obj_t *obj33;
    lv_obj_t *obj34;
    lv_obj_t *programs_select_left_up_arrow;
    lv_obj_t *programs_select_right_up_arrow;
    lv_obj_t *obj35;
    lv_obj_t *obj36;
    lv_obj_t *programs_select_left_down_arrow;
    lv_obj_t *programs_select_right_down_arrow;
    lv_obj_t *programs_select_roller;
    lv_obj_t *obj37;
    lv_obj_t *obj38;
    lv_obj_t *obj39;
    lv_obj_t *fitness_test_select_left_up_arrow;
    lv_obj_t *fitness_test_select_right_up_arrow;
    lv_obj_t *obj40;
    lv_obj_t *obj41;
    lv_obj_t *fitness_test_select_left_down_arrow;
    lv_obj_t *fitness_test_select_right_down_arrow;
    lv_obj_t *fitness_test_select_roller;
    lv_obj_t *obj42;
    lv_obj_t *start_count_number_label_1;
    lv_obj_t *obj43;
    lv_obj_t *start_count_number_label_2;
    lv_obj_t *obj44;
    lv_obj_t *start_count_number_label_3;
    lv_obj_t *obj45;
    lv_obj_t *obj46;
    lv_obj_t *obj47;
    lv_obj_t *time_set_value;
    lv_obj_t *obj48;
    lv_obj_t *obj49;
    lv_obj_t *obj50;
    lv_obj_t *level_set_value;
    lv_obj_t *obj51;
    lv_obj_t *weight_set_line;
    lv_obj_t *obj52;
    lv_obj_t *weight_set_go;
    lv_obj_t *weight_set_right_arrow;
    lv_obj_t *obj53;
    lv_obj_t *weight_set_value;
    lv_obj_t *obj54;
    lv_obj_t *weight_set_line_1;
    lv_obj_t *weight_set_right_arrow_1;
    lv_obj_t *obj55;
    lv_obj_t *obj56;
    lv_obj_t *height_set_value;
    lv_obj_t *obj57;
    lv_obj_t *obj58;
    lv_obj_t *obj59;
    lv_obj_t *age_set_value;
    lv_obj_t *obj60;
    lv_obj_t *obj61;
    lv_obj_t *obj62;
    lv_obj_t *heart_rate_set_value;
    lv_obj_t *obj63;
    lv_obj_t *obj64;
    lv_obj_t *obj65;
    lv_obj_t *target_hr_value;
    lv_obj_t *obj66;
    lv_obj_t *obj67;
    lv_obj_t *gender_set_go;
    lv_obj_t *gender_set_right_arrow;
    lv_obj_t *gender_set_male;
    lv_obj_t *gender_set_female;
    lv_obj_t *obj68;
    lv_obj_t *obj69;
    lv_obj_t *obj70;
    lv_obj_t *obj71;
    lv_obj_t *obj72;
    lv_obj_t *obj73;
    lv_obj_t *obj74;
    lv_obj_t *obj75;
    lv_obj_t *obj76;
    lv_obj_t *obj77;
    lv_obj_t *obj78;
    lv_obj_t *obj79;
    lv_obj_t *obj80;
    lv_obj_t *obj81;
    lv_obj_t *obj82;
    lv_obj_t *obj83;
    lv_obj_t *usb_updata_arc;
    lv_obj_t *usb_updata_label;
    lv_obj_t *usb_updata_finish_label;
} objects_t;

extern objects_t objects;

enum ScreensEnum {
    SCREEN_ID_HOME_SCREEN = 1,
    SCREEN_ID_LANDMARKS_SELECT_SCREEN = 2,
    SCREEN_ID_GO_START_SCREEN = 3,
    SCREEN_ID_SUMMARY_SCREEN = 4,
    SCREEN_ID_LANGUAGE_SELECT_SCREEN = 5,
    SCREEN_ID_PROGRAMS_SELECT_SCREEN = 6,
    SCREEN_ID_FITNESS_TEST_SELECT_SCREEN = 7,
    SCREEN_ID_START_COUNT_NUMBER_SCREEN = 8,
    SCREEN_ID_TIME_SET_SCREEN = 9,
    SCREEN_ID_LEVEL_SET_SCREEN = 10,
    SCREEN_ID_WEIGHT_SET_SCREEN = 11,
    SCREEN_ID_HEIGHT_SET_SCREEN = 12,
    SCREEN_ID_AGE_SET_SCREEN = 13,
    SCREEN_ID_HEART_RATE_SET_SCREEN = 14,
    SCREEN_ID_TARGET_HR_SCREEN = 15,
    SCREEN_ID_GENDER_SET_SCREEN = 16,
    SCREEN_ID_HEART_RATE_REMIND_SCREEN = 17,
    SCREEN_ID_BT_PAIR_SCREEN = 18,
    SCREEN_ID_BT_HEART_RATE_MONITOR_SCREEN = 19,
    SCREEN_ID_BT_SEARCHING_SCREEN = 20,
    SCREEN_ID_USB_UPDATA_PROGRESS_SCREEN = 21,
};

void create_screen_home_screen();
void tick_screen_home_screen();

void create_screen_landmarks_select_screen();
void tick_screen_landmarks_select_screen();

void create_screen_go_start_screen();
void tick_screen_go_start_screen();

void create_screen_summary_screen();
void tick_screen_summary_screen();

void create_screen_language_select_screen();
void tick_screen_language_select_screen();

void create_screen_programs_select_screen();
void tick_screen_programs_select_screen();

void create_screen_fitness_test_select_screen();
void tick_screen_fitness_test_select_screen();

void create_screen_start_count_number_screen();
void tick_screen_start_count_number_screen();

void create_screen_time_set_screen();
void tick_screen_time_set_screen();

void create_screen_level_set_screen();
void tick_screen_level_set_screen();

void create_screen_weight_set_screen();
void tick_screen_weight_set_screen();

void create_screen_height_set_screen();
void tick_screen_height_set_screen();

void create_screen_age_set_screen();
void tick_screen_age_set_screen();

void create_screen_heart_rate_set_screen();
void tick_screen_heart_rate_set_screen();

void create_screen_target_hr_screen();
void tick_screen_target_hr_screen();

void create_screen_gender_set_screen();
void tick_screen_gender_set_screen();

void create_screen_heart_rate_remind_screen();
void tick_screen_heart_rate_remind_screen();

void create_screen_bt_pair_screen();
void tick_screen_bt_pair_screen();

void create_screen_bt_heart_rate_monitor_screen();
void tick_screen_bt_heart_rate_monitor_screen();

void create_screen_bt_searching_screen();
void tick_screen_bt_searching_screen();

void create_screen_usb_updata_progress_screen();
void tick_screen_usb_updata_progress_screen();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();


#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/