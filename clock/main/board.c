// Pins, registers and timings come from Waveshare's own examples and schematic (V1.1) for the ESP32-S3-Touch-LCD-4.3C
#include "board.h"
#include <math.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include "app.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "plat.h"
#include "sdmmc_cmd.h"
#include "ui.h"

static const char *TAG = "board";
static i2c_master_bus_handle_t bus; static i2c_master_dev_handle_t io, rtc, codec, touch; static SemaphoreHandle_t io_mx;

static i2c_master_dev_handle_t find(uint8_t addr, const char *name) {
    if (i2c_master_probe(bus, addr, 60) != ESP_OK) { ESP_LOGW(TAG, "no %s at 0x%02x", name, addr); return NULL; }
    i2c_device_config_t c = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 400000 }; i2c_master_dev_handle_t h = NULL; i2c_master_bus_add_device(bus, &c, &h); return h;
}
static esp_err_t wr(i2c_master_dev_handle_t d, uint8_t reg, uint8_t v) { uint8_t b[2] = { reg, v }; return d ? i2c_master_transmit(d, b, 2, 60) : ESP_ERR_NOT_FOUND; }
static int rd(i2c_master_dev_handle_t d, uint8_t reg) { uint8_t v = 0; return d && i2c_master_transmit_receive(d, &reg, 1, &v, 1, 60) == ESP_OK ? v : -1; }

// ---- I/O expander: 0 DI0, 1 touch reset, 2 backlight, 3 amplifier, 4 card select, 5 DI1, 6 DO0, 7 DO1 ----
enum { X_TOUCH_RST = 1, X_LIGHT, X_AMP, X_CARD, X_DO0 = 6, X_DO1 };
static uint8_t xout = 0xF7;  // amplifier off; DO0 and DO1 high means both strips off
static void xset(int pin, bool on) { xSemaphoreTake(io_mx, portMAX_DELAY); uint8_t v = on ? xout | 1 << pin : xout & ~(1 << pin); if (v != xout) { xout = v; wr(io, 0x03, v); } xSemaphoreGive(io_mx); }
void board_backlight(int p) {
    static int now = -1; if (p == now) return;
    now = p; if (p > 0) { int off = (int)lroundf(97 - 97 * powf(p / 100.0f, 1.8f)); wr(io, 0x05, (uint8_t)(off * 255 / 100)); }  // this chip's number is how much to dim
    xset(X_LIGHT, p > 0);
}
void board_lamp(int level) { xset(X_DO0, level < 1); xset(X_DO1, level < 2); }  // the outputs switch on when low
int board_button(void) { int v = rd(io, 0x04); return v < 0 ? -1 : !(v & 1); }

// ---- PCF85063A clock chip, kept in UTC ----
static int bcd(int v) { return (v >> 4) * 10 + (v & 15); }
time_t board_rtc_get(void) {
    uint8_t r = 0x04, b[7]; if (!rtc || i2c_master_transmit_receive(rtc, &r, 1, b, 7, 60) != ESP_OK || b[0] & 0x80) return 0;  // top bit: it stopped at some point
    int y = 2000 + bcd(b[6]), m = bcd(b[5] & 31), d = bcd(b[3] & 63); time_t t = (time_t)days_from_civil(y, m, d) * 86400 + bcd(b[2] & 63) * 3600 + bcd(b[1] & 127) * 60 + bcd(b[0] & 127); return y >= 2026 && m >= 1 && m <= 12 && d >= 1 ? t : 0;
}
void board_rtc_set(time_t t) {
    int y, m, d; civil_from_days((int32_t)(t / 86400), &y, &m, &d); int s = (int)(t % 86400);
#define B(v) (uint8_t)((v) / 10 << 4 | (v) % 10)
    uint8_t b[8] = { 0x04, B(s % 60), B(s / 60 % 60), B(s / 3600), B(d), (uint8_t)((t / 86400 + 4) % 7), B(m), B(y - 2000) }; if (rtc) i2c_master_transmit(rtc, b, 8, 60);
}

// ---- sound: I2S to the ES8311, then the amplifier ----
static i2s_chan_handle_t tx; static int rate_now, volume_now = 50; static bool tx_on;
static uint8_t volume_reg(int p) { float db = p > 0 ? 40 * log10f(p / 100.0f) : -95; int r = 0xBF + (int)lroundf(db * 2); return (uint8_t)(r < 0 ? 0 : r); }  // 0xBF is 0 dB, half a dB each
static void codec_on(int rate) {
    static const uint8_t OPEN[][2] = { {0x0D, 0xFA}, {0x44, 0x08}, {0x44, 0x08}, {0x01, 0x30}, {0x02, 0x00}, {0x03, 0x10}, {0x16, 0x24}, {0x04, 0x10}, {0x05, 0x00}, {0x0B, 0x00}, {0x0C, 0x00}, {0x10, 0x1F}, {0x11, 0x7F}, {0x00, 0x80}, {0x01, 0x3F}, {0x13, 0x10}, {0x1B, 0x0A}, {0x1C, 0x6A}, {0x44, 0x58},
        {0x09, 0x0C}, {0x0A, 0x0C}, {0x02, 0x00}, {0x05, 0x00}, {0x03, 0x10}, {0x07, 0x00}, {0x08, 0xFF}, {0x06, 0x03}, {0x00, 0x80}, {0x01, 0x3F}, {0x17, 0xBF}, {0x0E, 0x02}, {0x12, 0x00}, {0x14, 0x1A}, {0x0D, 0x01}, {0x15, 0x40}, {0x37, 0x08}, {0x45, 0x00} };
    for (size_t i = 0; i < sizeof OPEN / 2; i++) wr(codec, OPEN[i][0], OPEN[i][1]);
    wr(codec, 0x04, rate <= 16000 ? 0x20 : 0x10); wr(codec, 0x32, volume_reg(volume_now)); wr(codec, 0x31, 0x00);
}
static void codec_off(void) { static const uint8_t OFF[][2] = { {0x31, 0x60}, {0x32, 0x00}, {0x17, 0x00}, {0x0E, 0xFF}, {0x12, 0x02}, {0x14, 0x00}, {0x0D, 0xFA}, {0x15, 0x00}, {0x02, 0x10}, {0x00, 0x00}, {0x00, 0x1F}, {0x01, 0x30}, {0x01, 0x00}, {0x45, 0x00}, {0x0D, 0xFC}, {0x02, 0x00} }; for (size_t i = 0; i < sizeof OFF / 2; i++) wr(codec, OFF[i][0], OFF[i][1]); }
bool plat_audio_open(int rate) {
#ifdef CONFIG_AZAN_EMULATOR
    rate_now = rate; tx_on = true; return true;  // no sound chip there: just keep time
#endif
    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(rate);  // master clock is 256 times the rate, so the chip's dividers never change
    if (!tx) {
        i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER); c.dma_desc_num = 8; c.dma_frame_num = 512; c.auto_clear = true;
        i2s_std_config_t s = { .clk_cfg = clk, .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO), .gpio_cfg = { .mclk = GPIO_NUM_6, .bclk = GPIO_NUM_44, .ws = GPIO_NUM_16, .dout = GPIO_NUM_15, .din = I2S_GPIO_UNUSED } };
        if (i2s_new_channel(&c, &tx, NULL) != ESP_OK || i2s_channel_init_std_mode(tx, &s) != ESP_OK) { ESP_LOGE(TAG, "sound failed to start"); return false; }
    } else if (rate != rate_now) i2s_channel_reconfig_std_clock(tx, &clk);
    rate_now = rate; if (i2s_channel_enable(tx) != ESP_OK) return false;
    tx_on = true; codec_on(rate); vTaskDelay(pdMS_TO_TICKS(30)); xset(X_AMP, true); vTaskDelay(pdMS_TO_TICKS(20)); return true;
}
void plat_audio_write(const int16_t *x, int n) {
#ifdef CONFIG_AZAN_EMULATOR
    vTaskDelay(pdMS_TO_TICKS(n * 1000 / rate_now)); return;
#endif
    int16_t b[256]; while (n > 0 && tx_on) { int k = n > 128 ? 128 : n; for (int i = 0; i < k; i++) b[2 * i] = b[2 * i + 1] = x[i]; size_t w; if (i2s_channel_write(tx, b, k * 4, &w, 1000) != ESP_OK) break; x += k; n -= k; } }
void plat_audio_close(void) {
#ifdef CONFIG_AZAN_EMULATOR
    tx_on = false;
#endif
    if (!tx_on) return;
    int16_t z[128] = {0}; for (int i = 0; i < 40; i++) plat_audio_write(z, 128); xset(X_AMP, false); vTaskDelay(pdMS_TO_TICKS(10)); codec_off(); i2s_channel_disable(tx); tx_on = false; }
void plat_audio_volume(int p) { volume_now = p; if (tx_on) wr(codec, 0x32, volume_reg(p)); }

// ---- storage: part of the board's own flash, and a microSD card if there is one ----
static bool have_flash, have_sd;
void board_storage_init(void) {
    esp_vfs_fat_mount_config_t c = { .format_if_mount_failed = true, .max_files = 6, .allocation_unit_size = 4096 }; static wl_handle_t wl;
    have_flash = esp_vfs_fat_spiflash_mount_rw_wl("/azan", "storage", &c, &wl) == ESP_OK; if (!have_flash) { ESP_LOGE(TAG, "the built-in storage didn't open"); }
#ifndef CONFIG_AZAN_EMULATOR
    xset(X_CARD, true); sdmmc_host_t h = SDMMC_HOST_DEFAULT(); h.max_freq_khz = SDMMC_FREQ_HIGHSPEED; sdmmc_slot_config_t s = SDMMC_SLOT_CONFIG_DEFAULT(); s.width = 1; s.clk = GPIO_NUM_12; s.cmd = GPIO_NUM_11; s.d0 = GPIO_NUM_13; s.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    c.format_if_mount_failed = false; sdmmc_card_t *card; have_sd = esp_vfs_fat_sdmmc_mount("/sd", &h, &s, &c, &card) == ESP_OK; if (have_sd) mkdir("/sd/azan", 0775);
#endif
    ESP_LOGI(TAG, "built-in storage %d, card %d", have_flash, have_sd);
}
const char *plat_dir(bool sd) { return sd ? have_sd ? "/sd/azan" : NULL : "/azan"; }
static int64_t room(bool sd, bool total) { uint64_t t = 0, f = 0; if (!(sd ? have_sd : have_flash) || esp_vfs_fat_info(sd ? "/sd" : "/azan", &t, &f) != ESP_OK) return 0; return (int64_t)(total ? t : f); }
int64_t plat_free(bool sd) { return room(sd, false); }
int64_t plat_total(bool sd) { return room(sd, true); }

// ---- touch: GT911 ----
static volatile bool touch_seen; static uint8_t touch_addr;
static bool gt_read(uint16_t reg, uint8_t *b, size_t n) { uint8_t r[2] = { reg >> 8, reg & 255 }; return touch && i2c_master_transmit_receive(touch, r, 2, b, n, 60) == ESP_OK; }
static void touch_init(void) {
    // Holding the interrupt pin low through reset picks address 0x5D
    gpio_config_t g = { .pin_bit_mask = 1ULL << 4, .mode = GPIO_MODE_OUTPUT }; gpio_config(&g); gpio_set_level(4, 0); xset(X_TOUCH_RST, false); vTaskDelay(pdMS_TO_TICKS(100)); gpio_set_level(4, 0); vTaskDelay(pdMS_TO_TICKS(100)); xset(X_TOUCH_RST, true); vTaskDelay(pdMS_TO_TICKS(200)); g.mode = GPIO_MODE_INPUT; gpio_config(&g);
    touch_addr = 0x5D; touch = find(0x5D, "touch chip"); if (!touch) { touch_addr = 0x14; touch = find(0x14, "touch chip"); }
}
static void touch_read(lv_indev_t *i, lv_indev_data_t *d) {
    static lv_point_t p; static bool down; static int64_t seen; uint8_t s, b[5];
    if (gt_read(0x814E, &s, 1) && s & 0x80) {
        down = (s & 15) && gt_read(0x814F, b, 5); if (down) { p.x = b[1] | b[2] << 8; p.y = b[3] | b[4] << 8; if (p.x > 799) p.x = 799; if (p.y > 479) p.y = 479; seen = esp_timer_get_time(); }
        uint8_t z[3] = { 0x81, 0x4E, 0 }; i2c_master_transmit(touch, z, 3, 60);
    } else if (down && esp_timer_get_time() - seen > 200000) down = false;
    if (down) { touch_seen = true; ui_note_touch(); }
    d->point = p; d->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
bool board_touched(void) { bool t = touch_seen; touch_seen = false; return t; }

// ---- 800 x 480 screen, two frame buffers in the external RAM ----
static esp_lcd_panel_handle_t panel; static TaskHandle_t draw_task;
static bool IRAM_ATTR frame_done(esp_lcd_panel_handle_t p, const esp_lcd_rgb_panel_event_data_t *e, void *u) { BaseType_t w = pdFALSE; if (draw_task) vTaskNotifyGiveFromISR(draw_task, &w); return w == pdTRUE; }
#ifdef CONFIG_AZAN_EMULATOR
static const void *shown; const void *board_picture(void) { return shown; }
#endif
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
#ifdef CONFIG_AZAN_EMULATOR
    shown = px;
#endif
    if (lv_display_flush_is_last(d)) { esp_lcd_panel_draw_bitmap(panel, 0, 0, 800, 480, px); ulTaskNotifyTake(pdTRUE, 0); ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(120)); }  // wait until the other buffer is free
    lv_display_flush_ready(d);
}
static uint32_t ticks(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
esp_err_t board_display_start(void) {
    draw_task = xTaskGetCurrentTaskHandle();
    esp_lcd_rgb_panel_config_t c = {
        .clk_src = LCD_CLK_SRC_DEFAULT, .data_width = 16, .bits_per_pixel = 16, .num_fbs = 2, .bounce_buffer_size_px = 800 * 10, .sram_trans_align = 4, .psram_trans_align = 64,
        .timings = { .pclk_hz = 16000000, .h_res = 800, .v_res = 480, .hsync_pulse_width = 4, .hsync_back_porch = 8, .hsync_front_porch = 8, .vsync_pulse_width = 4, .vsync_back_porch = 8, .vsync_front_porch = 8, .flags.pclk_active_neg = 1 },
        .hsync_gpio_num = 46, .vsync_gpio_num = 3, .de_gpio_num = 5, .pclk_gpio_num = 7, .disp_gpio_num = -1, .data_gpio_nums = { 14, 38, 18, 17, 10, 39, 0, 45, 48, 47, 21, 1, 2, 42, 41, 40 }, .flags.fb_in_psram = 1 };
    esp_err_t e = esp_lcd_new_rgb_panel(&c, &panel); if (e != ESP_OK) { ESP_LOGE(TAG, "screen: %s", esp_err_to_name(e)); return e; }
    esp_lcd_rgb_panel_event_callbacks_t cb = { .on_bounce_frame_finish = frame_done }; esp_lcd_rgb_panel_register_event_callbacks(panel, &cb, NULL); esp_lcd_panel_reset(panel); e = esp_lcd_panel_init(panel); if (e != ESP_OK) return e;
    void *a, *b; esp_lcd_rgb_panel_get_frame_buffer(panel, 2, &a, &b); touch_init(); lv_init(); lv_tick_set_cb(ticks);
    lv_display_t *d = lv_display_create(800, 480); lv_display_set_buffers(d, a, b, 800 * 480 * 2, LV_DISPLAY_RENDER_MODE_DIRECT); lv_display_set_flush_cb(d, flush);
    lv_indev_t *i = lv_indev_create(); lv_indev_set_type(i, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(i, touch_read); return ESP_OK;
}

void board_init(void) {
    io_mx = xSemaphoreCreateMutex(); i2c_master_bus_config_t b = { .i2c_port = I2C_NUM_0, .sda_io_num = GPIO_NUM_8, .scl_io_num = GPIO_NUM_9, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true }; ESP_ERROR_CHECK(i2c_new_master_bus(&b, &bus));
    io = find(0x24, "I/O expander"); wr(io, 0x03, xout); wr(io, 0x02, 0xDE);  // DI0 and DI1 are inputs, the rest outputs
    rtc = find(0x51, "clock chip"); wr(rtc, 0x00, 0x01); codec = find(0x18, "sound chip"); codec_off();
}

// ---- LVGL's memory: the large external RAM ----
void lv_mem_init(void) {} void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void *m, size_t n) { return NULL; } void lv_mem_remove_pool(lv_mem_pool_t p) {}
void *lv_malloc_core(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
void *lv_realloc_core(void *p, size_t n) { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
void lv_free_core(void *p) { heap_caps_free(p); }
void lv_mem_monitor_core(lv_mem_monitor_t *m) { memset(m, 0, sizeof *m); } lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
