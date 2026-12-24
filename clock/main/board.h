// The Waveshare ESP32-S3-Touch-LCD-4.3C board: pins and chips
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "esp_err.h"
void board_init(void);                 // I2C, expander, clock chip, sound chip. Missing chips are only noted
void board_storage_init(void);
esp_err_t board_display_start(void);   // screen, touch and LVGL. Call from the task that will run LVGL
void board_backlight(int percent);     // 0 = off
void board_lamp(int level);            // 0..2 light strips
int board_button(void);                // 1 pressed, 0 released, -1 unknown
bool board_touched(void);              // true once after each touch
time_t board_rtc_get(void);            // 0 if the clock chip has no valid time
void board_rtc_set(time_t t);
