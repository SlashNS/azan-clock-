// Made by tools/make_art.py. The pictures are pulled in from the .bin files next to this one.
#include "ui_assets.h"
#ifdef ESP_PLATFORM
#define SEC ".rodata.ui_assets"
#else
#define SEC ".rodata"
#endif
#define PIC(n, w_, h_, fmt, stride_) \
    __asm__(".pushsection " SEC ", \"a\"\n.balign 4\nui_" #n "_data:\n.incbin \"" ASSET_DIR "/" #n ".bin\"\nui_" #n "_end:\n.balign 4\n.popsection"); \
    extern const uint8_t ui_##n##_data[]; \
    const lv_image_dsc_t n = { .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = fmt, .w = w_, .h = h_, .stride = stride_ }, .data_size = (stride_) * (h_), .data = ui_##n##_data };
PIC(arch_card, 122, 138, LV_COLOR_FORMAT_A8, 122)
PIC(ar_fajr_l, 183, 158, LV_COLOR_FORMAT_A8, 183)
PIC(ar_fajr_m, 98, 85, LV_COLOR_FORMAT_A8, 98)
PIC(ar_fajr_s, 45, 40, LV_COLOR_FORMAT_A8, 45)
PIC(ar_sunrise_l, 267, 101, LV_COLOR_FORMAT_A8, 267)
PIC(ar_sunrise_m, 142, 55, LV_COLOR_FORMAT_A8, 142)
PIC(ar_sunrise_s, 65, 27, LV_COLOR_FORMAT_A8, 65)
PIC(ar_dhuhr_l, 200, 126, LV_COLOR_FORMAT_A8, 200)
PIC(ar_dhuhr_m, 107, 68, LV_COLOR_FORMAT_A8, 107)
PIC(ar_dhuhr_s, 49, 32, LV_COLOR_FORMAT_A8, 49)
PIC(ar_asr_l, 200, 99, LV_COLOR_FORMAT_A8, 200)
PIC(ar_asr_m, 107, 54, LV_COLOR_FORMAT_A8, 107)
PIC(ar_asr_s, 49, 26, LV_COLOR_FORMAT_A8, 49)
PIC(ar_maghrib_l, 229, 138, LV_COLOR_FORMAT_A8, 229)
PIC(ar_maghrib_m, 123, 74, LV_COLOR_FORMAT_A8, 123)
PIC(ar_maghrib_s, 56, 35, LV_COLOR_FORMAT_A8, 56)
PIC(ar_isha_l, 215, 98, LV_COLOR_FORMAT_A8, 215)
PIC(ar_isha_m, 115, 54, LV_COLOR_FORMAT_A8, 115)
PIC(ar_isha_s, 53, 26, LV_COLOR_FORMAT_A8, 53)
PIC(ar_salam, 204, 79, LV_COLOR_FORMAT_A8, 204)
PIC(ic_gear, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_lamp, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_back, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_play, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_stop, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_down, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_tick, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_belloff, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_wifioff, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_alarm, 30, 30, LV_COLOR_FORMAT_A8, 30)
PIC(ic_sound, 44, 44, LV_COLOR_FORMAT_A8, 44)
PIC(ic_note, 44, 44, LV_COLOR_FORMAT_A8, 44)
PIC(ic_sun, 44, 44, LV_COLOR_FORMAT_A8, 44)
PIC(ic_phone, 44, 44, LV_COLOR_FORMAT_A8, 44)
PIC(ic_bell, 44, 44, LV_COLOR_FORMAT_A8, 44)
PIC(ic_chip, 44, 44, LV_COLOR_FORMAT_A8, 44)
PIC(ic_trash, 30, 30, LV_COLOR_FORMAT_A8, 30)
#define RAW(n) __asm__(".pushsection " SEC ", \"a\"\n.global ui_" #n "_data\n.global ui_" #n "_end\n.balign 4\nui_" #n "_data:\n.incbin \"" ASSET_DIR "/" #n ".z\"\nui_" #n "_end:\n.byte 0\n.balign 4\n.popsection");
RAW(bg_home)
RAW(bg_azan)
RAW(bg_page)
