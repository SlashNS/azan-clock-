#pragma once
#ifdef __cplusplus
extern "C" {
#endif
void ui_init(void);          // after LVGL and the display are up
void ui_tick(void);          // about four times a second, from the LVGL thread
int ui_backlight(void);      // the brightness the screen wants now, 0..100
void ui_note_touch(void);    // the screen was touched
void ui_show(const char *page); // for tests: "home", "menu", "azans", ...
#ifdef __cplusplus
}
#endif
