// Draws the clock's touchscreen pages on a PC, using the clock's own code
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "app.h"
#include "lvgl.h"
#include "pc_plat.h"
#include "plat.h"
#include "secure.h"
#include "ui.h"
static uint16_t fb[800 * 480]; static const char *out; static uint32_t fake_ms;
static uint32_t tick(void) { return fake_ms; }
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *p) { (void)a; (void)p; lv_display_flush_ready(d); }
static void frames(int n) { for (int i = 0; i < n; i++) { fake_ms += 30; app_tick(plat_now()); ui_tick(); lv_timer_handler(); } }
static void save(const char *name) { frames(4); char p[200]; snprintf(p, sizeof p, "%s/%s.raw", out, name); FILE *f = fopen(p, "wb"); fwrite(fb, 2, 800 * 480, f); fclose(f); printf("%-12s backlight %d%%\n", name, ui_backlight()); }
static void at(int y, int m, int d, int H, int M) { struct tm t = { .tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_hour = H, .tm_min = M, .tm_isdst = -1 }; pc_shift = mktime(&t) - time(NULL); }
static void tap(int x, int y);
static lv_indev_t *in; static lv_point_t pt; static bool down; static void rd(lv_indev_t *i, lv_indev_data_t *d) { (void)i; d->point = pt; d->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; }
static void tap(int x, int y) { pt.x = x; pt.y = y; down = true; ui_note_touch(); frames(3); down = false; frames(3); }
int main(int argc, char **argv) {
    out = argc > 1 ? argv[1] : "/tmp"; strcpy(pc_dir, "/tmp/azscreens"); mkdir(pc_dir, 0755); pc_realtime = true; pc_ap = true; pc_time_ok = false; remove("/tmp/azclock-settings.json"); app_init();
    lv_init(); lv_tick_set_cb(tick); lv_display_t *d = lv_display_create(800, 480); lv_display_set_buffers(d, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT); lv_display_set_flush_cb(d, flush); in = lv_indev_create(); lv_indev_set_type(in, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(in, rd);
    ui_init(); save("s0_first"); ui_show("home"); save("s1_notime"); pc_ap = false; pc_time_ok = true;
    settings_from_json(&S, "{\"located\":true,\"city\":\"San Jose\",\"country\":\"US\",\"lat\":37.339,\"lon\":-121.895,\"tz\":\"PST8PDT,M3.2.0,M11.1.0\",\"tzname\":\"America/Los_Angeles\",\"method\":\"isna\",\"alarms\":[{\"on\":true,\"hh\":6,\"mm\":45,\"days\":62,\"label\":\"School run\"}]}"); app_settings_changed(false);
    char tmp[200], err[128]; const char *T[] = { "Makkah, Masjid al-Haram", "Fajr azan, Malik Shaibah", "أذان المدينة المنورة" };
    for (int i = 0; i < 3; i++) { for (int k = 0; k < 400 && lib_job().busy; k++) usleep(20000); if (lib_upload_begin(tmp, sizeof tmp, 1000, err, sizeof err)) { char c[500]; snprintf(c, sizeof c, "cp '%s' '%s'", argc > 2 ? argv[2] : "x.mp3", tmp); int rc = system(c); lib_upload_end(tmp, T[i], i == 1, rc == 0); } }
    for (int k = 0; k < 400 && (lib_job().busy || lib_count() < 3); k++) usleep(20000);
    at(2026, 12, 23, 9, 37); app_tick(plat_now()); ui_show("home"); save("s2_home"); at(2026, 12, 23, 14, 5); app_tick(plat_now()); S.h24 = true; S.p[3].on = false; save("s3_home24"); S.h24 = false; S.p[3].on = true;
    fake_ms += 20000; at(2026, 12, 23, 23, 12); app_tick(plat_now()); save("s4_night"); tap(400, 240); save("s5_woken"); fake_ms += 20000;
    at(2026, 12, 24, 5, 46); app_tick(plat_now()); save("s6_dawn1"); at(2026, 12, 24, 5, 57); app_tick(plat_now()); save("s7_dawn2");
    status_t s = app_status(); pc_shift = s.t[P_DHUHR] - 1 - time(NULL); app_tick(plat_now()); pc_shift += 2; app_tick(plat_now()); usleep(400000); save("s8_azan"); tap(400, 415); frames(5); printf("after tapping Stop: state %d\n", app_status().state);
    at(2027, 1, 4, 6, 44); app_tick(plat_now()); pc_shift += 60; app_tick(plat_now()); save("s9_alarm"); tap(400, 340); s = app_status(); printf("after tapping Snooze: state %d, snooze %ld s\n", s.state, (long)(s.snooze_until - plat_now())); ui_note_touch(); save("s10_snooze"); app_stop_button(true);
    S.p[1].pre = 10; at(2027, 1, 4, 9, 0); app_settings_changed(false); app_tick(plat_now()); s = app_status(); pc_shift = s.t[P_DHUHR] - 601 - time(NULL); app_tick(plat_now()); pc_shift += 2; app_tick(plat_now()); save("s11_notice"); app_stop_button(true); frames(3);
    at(2026, 12, 23, 9, 37); ui_show("home"); tap(56, 290); save("s12_menu"); tap(146, 180); save("s13_volume"); tap(48, 44); tap(654, 180); save("s14_prayers"); tap(300, 130); save("s15_pick"); tap(48, 44); tap(48, 44); tap(400, 180); save("s16_azans"); tap(676, 44); save("s17_more"); ui_show("screen"); save("s18_screen"); ui_show("phone"); save("s19_phone"); ui_show("soft"); save("s20_soft"); plat_save("phones", "[{\"id\":\"00000001\",\"name\":\"Aisha's iPhone\",\"key\":\"0000000000000000000000000000000000000000000000000000000000000001\"},{\"id\":\"00000002\",\"name\":\"Yusuf's Pixel\",\"key\":\"0000000000000000000000000000000000000000000000000000000000000002\"}]"); secure_init(); ui_show("phone"); save("s21_phone2"); ui_show("phones"); tap(654, 130); save("s22_phones"); pc_ap = true; ui_show("phone"); save("s23_setup"); pc_ap = false;
    return 0;
}
