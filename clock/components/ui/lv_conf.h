// LVGL settings for the clock. Anything not here keeps LVGL's default.
#ifndef LV_CONF_H
#define LV_CONF_H
#include <stdint.h>
#define LV_COLOR_DEPTH 16
#ifdef ESP_PLATFORM
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CUSTOM   /* board.c keeps LVGL's memory in the large external RAM */
#else
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#endif
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB
#define LV_DEF_REFR_PERIOD 25
#define LV_DPI_DEF 170
#define LV_USE_OS LV_OS_NONE
#define LV_DRAW_SW_DRAW_UNIT_CNT 1
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(font_time) LV_FONT_DECLARE(font_xl) LV_FONT_DECLARE(font_l) LV_FONT_DECLARE(font_m) LV_FONT_DECLARE(font_s)
#define LV_FONT_DEFAULT &font_m
#define LV_USE_BIDI 1
#define LV_BIDI_BASE_DIR_DEF LV_BASE_DIR_LTR
#define LV_USE_ARABIC_PERSIAN_CHARS 1
#define LV_USE_QRCODE 1
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0
#define LV_USE_OBSERVER 0
#define LV_BUILD_EXAMPLES 0
#define LV_USE_ANIMIMG 0
#define LV_USE_CALENDAR 0
#define LV_USE_CHART 0
#define LV_USE_KEYBOARD 0
#define LV_USE_MENU 0
#define LV_USE_SPINBOX 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0
#define LV_USE_SPAN 0
#define LV_USE_MSGBOX 0
#define LV_USE_LIST 0
#define LV_USE_LED 0
#define LV_USE_LOTTIE 0
#define LV_USE_SCALE 0
#define LV_USE_TABLE 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_BUTTONMATRIX 0
#endif
