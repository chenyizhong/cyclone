#ifndef EEZ_LVGL_UI_IMAGES_H
#define EEZ_LVGL_UI_IMAGES_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const lv_img_dsc_t img_bt;
extern const lv_img_dsc_t img_left_arrow;
extern const lv_img_dsc_t img_right_arrow;
extern const lv_img_dsc_t img_up_arrow;
extern const lv_img_dsc_t img_down_arrow;
extern const lv_img_dsc_t img_confirm_arrow;
extern const lv_img_dsc_t img_plus_key;
extern const lv_img_dsc_t img_substract_key;
extern const lv_img_dsc_t img_landmarks;
extern const lv_img_dsc_t img_language;
extern const lv_img_dsc_t img_program;
extern const lv_img_dsc_t img_circle;
extern const lv_img_dsc_t img_elcastillo;
extern const lv_img_dsc_t img_correct;
extern const lv_img_dsc_t img_error;
extern const lv_img_dsc_t img_heart_rate;
extern const lv_img_dsc_t img_calories;
extern const lv_img_dsc_t img_incline;
extern const lv_img_dsc_t img_speed;
extern const lv_img_dsc_t img_time;
extern const lv_img_dsc_t img_watts;
extern const lv_img_dsc_t img_right_turn_arrow;
extern const lv_img_dsc_t img_paused;
extern const lv_img_dsc_t img_language_change;
extern const lv_img_dsc_t img_video;
extern const lv_img_dsc_t img_usb_updata_circle;
extern const lv_img_dsc_t img_sydney_opera_house;

#ifndef EXT_IMG_DESC_T
#define EXT_IMG_DESC_T
typedef struct _ext_img_desc_t {
    const char *name;
    const lv_img_dsc_t *img_dsc;
} ext_img_desc_t;
#endif

extern const ext_img_desc_t images[27];


#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_IMAGES_H*/