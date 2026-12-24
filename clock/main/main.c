// Azan clock for the Waveshare ESP32-S3-Touch-LCD-4.3C
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "app.h"
#include "board.h"
#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_pthread.h"
#include "esp_random.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "miniz.h"
#include "net.h"
#include "nvs_flash.h"
#include "plat.h"
#include "ui.h"

static const char *TAG = "clock";
// ---- what the shared code needs from this board ----
time_t plat_now(void) { return time(NULL); }
bool plat_time_ok(void) { return time_trusted; }
void plat_set_time(time_t t) { struct timeval v = { .tv_sec = t }; settimeofday(&v, NULL); board_rtc_set(t); time_trusted = true; }
void plat_sleep_ms(int ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
int64_t plat_up_ms(void) { return esp_timer_get_time() / 1000; }
void plat_random(void *b, size_t n) { esp_fill_random(b, n); }
void *plat_big_alloc(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
void *plat_fast_alloc(size_t n) { void *p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); return p ? p : plat_big_alloc(n); }
bool plat_unzip(void *d, size_t n, const void *s, size_t sn) {
    tinfl_decompressor *t = plat_big_alloc(sizeof *t); if (!t) return false;  // 11 KB, too much for a task's stack
    tinfl_init(t); size_t in = sn, out = n; tinfl_status r = tinfl_decompress(t, s, &in, d, d, &out, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(t); return r == TINFL_STATUS_DONE && out == n;
}
void plat_thread(void (*fn)(void *), void *arg, const char *name, int stack, int prio) { xTaskCreatePinnedToCore(fn, name, stack, arg, prio, NULL, 0); }
char *plat_load(const char *key) {
    nvs_handle_t h; if (nvs_open("clock", NVS_READONLY, &h) != ESP_OK) return NULL;
    size_t n = 0; char *b = NULL; if (nvs_get_str(h, key, NULL, &n) == ESP_OK && n && (b = malloc(n)) && nvs_get_str(h, key, b, &n) != ESP_OK) { free(b); b = NULL; }
    nvs_close(h); return b;
}
void plat_save(const char *key, const char *v) { nvs_handle_t h; if (nvs_open("clock", NVS_READWRITE, &h) != ESP_OK) return; if (nvs_set_str(h, key, v) != ESP_OK || nvs_commit(h) != ESP_OK) ESP_LOGE(TAG, "settings were not saved"); nvs_close(h); }
void plat_forget(void) { nvs_handle_t h; static const char *const N[] = { "clock", "net" }; for (int i = 0; i < 2; i++) if (nvs_open(N[i], NVS_READWRITE, &h) == ESP_OK) { nvs_erase_all(h); nvs_commit(h); nvs_close(h); } }

// ---- screen ----
#ifdef CONFIG_AZAN_EMULATOR
char emulator_page[16];  // tests ask for a page here
#endif
static void screen_task(void *arg) {
    if (board_display_start() != ESP_OK) { ESP_LOGE(TAG, "running without a screen"); vTaskDelete(NULL); }
    ui_init(); lv_timer_handler(); esp_task_wdt_add(NULL); int64_t next = 0; float light = 0;
    for (;;) {
        int64_t now = esp_timer_get_time(); if (now >= next) { next = now + 250000; ui_tick(); }
#ifdef CONFIG_AZAN_EMULATOR
        if (*emulator_page) { ui_show(emulator_page); *emulator_page = 0; }
#endif
        float want = ui_backlight(); light += (want - light) * 0.25f; if (light - want < 0.6f && want - light < 0.6f) light = want;
        board_backlight(want == 0 && light < 1 ? 0 : (int)(light + 0.5f)); uint32_t ms = lv_timer_handler(); esp_task_wdt_reset(); vTaskDelay(pdMS_TO_TICKS(ms < 5 ? 5 : ms > 30 ? 30 : ms));
    }
}
// ---- schedule, light strips and the golden tip ----
static void clock_task(void *arg) {
    esp_task_wdt_add(NULL); int held = 0, up = 9; bool pressed = false, longed = false; int64_t next = 0; int lamp = -1;
    for (;;) {
        int b = board_button(); if (b == 1) { held++; up = 0; } else if (b == 0) { up++; held = 0; }
        if (held >= 2 && !pressed) { pressed = true; longed = false; ui_note_touch(); app_stop_button(false); }
        if (pressed && held > 60 && !longed) { longed = true; app_stop_button(true); }  // held for 1.5 s
        if (up >= 3) pressed = false;
        int64_t now = esp_timer_get_time(); if (now >= next) { next = now + 200000; app_tick(plat_now()); int l = app_status().lamp; if (l != lamp) board_lamp(lamp = l); }
        esp_task_wdt_reset(); vTaskDelay(pdMS_TO_TICKS(25));
    }
}

static void *json_alloc(size_t n) { return heap_caps_malloc_prefer(n, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_8BIT); }
void app_main(void) {
    cJSON_Hooks hk = { .malloc_fn = json_alloc, .free_fn = free }; cJSON_InitHooks(&hk);
    esp_err_t e = nvs_flash_init(); if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); e = nvs_flash_init(); } ESP_ERROR_CHECK(e);
    board_init(); time_t t = board_rtc_get(); if (t) { struct timeval v = { .tv_sec = t }; settimeofday(&v, NULL); time_trusted = true; ESP_LOGI(TAG, "time from the clock chip"); }
    board_storage_init(); app_init();
    xTaskCreatePinnedToCore(clock_task, "clock", 6144, NULL, 6, NULL, 0); xTaskCreatePinnedToCore(screen_task, "screen", 12288, NULL, 5, NULL, 1); net_start();
    vTaskDelay(pdMS_TO_TICKS(30000)); esp_ota_mark_app_valid_cancel_rollback();  // half a minute without trouble: keep this version
    ESP_LOGI(TAG, "running, %u KB fast and %u KB large memory free", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}
