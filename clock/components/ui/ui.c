// Everything you see on the clock's 800 x 480 touchscreen
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "assets/ui_assets.h"
#include "lvgl.h"
#include "plat.h"

#define GOLD lv_color_hex(0xD9B25F)
#define IVORY lv_color_hex(0xF6ECD4)
#define MUTE lv_color_hex(0x9FB0CC)
#define LAPIS lv_color_hex(0x14294D)
#define TILE lv_color_hex(0x1D3A66)

enum { PG_NONE, PG_HOME, PG_NIGHT, PG_DAWN, PG_CALL, PG_MENU, PG_VOLUME, PG_PRAYERS, PG_PICK, PG_AZANS, PG_MORE, PG_SCREEN, PG_PHONE, PG_PHONES, PG_SOFT };
static int page, pick_for; static lv_obj_t *root; static uint32_t touched, redraw_key; static bool setup_seen;
static const lv_image_dsc_t *const AR_L[] = { &ar_fajr_l, &ar_sunrise_l, &ar_dhuhr_l, &ar_asr_l, &ar_maghrib_l, &ar_isha_l }, *const AR_M[] = { &ar_fajr_m, &ar_sunrise_m, &ar_dhuhr_m, &ar_asr_m, &ar_maghrib_m, &ar_isha_m }, *const AR_S[] = { &ar_fajr_s, &ar_sunrise_s, &ar_dhuhr_s, &ar_asr_s, &ar_maghrib_s, &ar_isha_s };
static struct { lv_obj_t *time, *ap, *d1, *d2, *info, *ic, *n_ar, *n_en, *n_t, *n_in, *hl[6], *c_ar[6], *c_en[6], *c_t[6], *bar, *lamp, *x1, *x2, *x3; } w;

static int six(int p5) { return p5 ? p5 + 1 : 0; }
static void clock_text(time_t t, char *out, size_t n, char *ap) {
    struct tm x; localtime_r(&t, &x); bool h24 = S.h24; int h = x.tm_hour;
    if (ap) strcpy(ap, h24 ? "" : h < 12 ? "AM" : "PM");
    if (!h24) h = h % 12 ? h % 12 : 12;
    snprintf(out, n, "%d:%02d%s", h, x.tm_min, ap || h24 ? "" : x.tm_hour < 12 ? " AM" : " PM");
}
static void span(char *o, size_t n, int s) { int m = (s + 59) / 60; if (m >= 60) snprintf(o, n, "in %d h %d min", m / 60, m % 60); else snprintf(o, n, "in %d min", m < 1 ? 1 : m); }

// ---- little builders ----
static lv_obj_t *box(lv_obj_t *p, int x, int y, int ww, int h) { lv_obj_t *o = lv_obj_create(p); lv_obj_remove_style_all(o); lv_obj_set_pos(o, x, y); lv_obj_set_size(o, ww, h); lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE); return o; }
static lv_obj_t *label(lv_obj_t *p, const lv_font_t *f, lv_color_t c, const char *t) { lv_obj_t *o = lv_label_create(p); lv_obj_set_style_text_font(o, f, 0); lv_obj_set_style_text_color(o, c, 0); lv_label_set_text(o, t); return o; }
static lv_obj_t *image(lv_obj_t *p, const lv_image_dsc_t *d, lv_color_t c) { lv_obj_t *o = lv_image_create(p); lv_image_set_src(o, d); lv_obj_set_style_image_recolor(o, c, 0); lv_obj_set_style_image_recolor_opa(o, d->header.cf == LV_COLOR_FORMAT_A8 ? LV_OPA_COVER : 0, 0); return o; }
static lv_obj_t *button(lv_obj_t *p, int x, int y, int ww, int h, int r, lv_color_t bg, lv_event_cb_t cb, intptr_t arg) {
    lv_obj_t *o = lv_button_create(p); lv_obj_remove_style_all(o); lv_obj_set_pos(o, x, y); lv_obj_set_size(o, ww, h); lv_obj_set_style_radius(o, r, 0); lv_obj_set_style_bg_color(o, bg, 0); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, lv_color_mix(lv_color_white(), bg, 40), LV_STATE_PRESSED); lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, (void *)arg); return o;
}
// Backgrounds are stored squeezed. Only the one on the screen is unpacked, which takes well under a second.
enum { BG_HOME, BG_AZAN, BG_PAGE };
static void background(int id) {
    static lv_image_dsc_t d; static uint8_t *px; static int have = -1; static const uint8_t *const Z[][2] = { { ui_bg_home_data, ui_bg_home_end }, { ui_bg_azan_data, ui_bg_azan_end }, { ui_bg_page_data, ui_bg_page_end } };
    if (!px) px = plat_big_alloc(800 * 480 * 2);
    if (!px) return;
    if (have != id) { if (!plat_unzip(px, 800 * 480 * 2, Z[id][0], Z[id][1] - Z[id][0])) memset(px, 0, 800 * 480 * 2); have = id; }
    d = (lv_image_dsc_t){ .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = 800, .h = 480, .stride = 1600 }, .data_size = 800 * 480 * 2, .data = px }; image(root, &d, IVORY);
}
static void go(int p); static void ev_go(lv_event_t *e) { go((int)(intptr_t)lv_event_get_user_data(e)); }
static void header(const char *title, int back) {
    background(BG_PAGE); lv_obj_t *b = button(root, 18, 16, 60, 56, 28, TILE, ev_go, back); lv_obj_center(image(b, &ic_back, IVORY)); lv_obj_set_pos(label(root, &font_l, IVORY, title), 98, 27);
}
static lv_obj_t *rows(int y) {  // a scrolling column
    lv_obj_t *c = lv_obj_create(root); lv_obj_remove_style_all(c); lv_obj_set_pos(c, 24, y); lv_obj_set_size(c, 752, 480 - y); lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(c, 10, 0); lv_obj_set_style_pad_bottom(c, 24, 0);
    lv_obj_set_scroll_dir(c, LV_DIR_VER); lv_obj_set_style_width(c, 6, LV_PART_SCROLLBAR); lv_obj_set_style_bg_color(c, GOLD, LV_PART_SCROLLBAR); lv_obj_set_style_bg_opa(c, 150, LV_PART_SCROLLBAR); lv_obj_set_style_radius(c, 3, LV_PART_SCROLLBAR); return c;
}
static lv_obj_t *row(lv_obj_t *c, int h) { lv_obj_t *r = box(c, 0, 0, 734, h); lv_obj_set_style_bg_color(r, TILE, 0); lv_obj_set_style_bg_opa(r, 225, 0); lv_obj_set_style_radius(r, 16, 0); return r; }
static void two_lines(lv_obj_t *r, const char *a, const char *b, int width) {
    lv_obj_t *l = label(r, &font_m, IVORY, a); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); lv_obj_set_size(l, width, 34); lv_obj_set_pos(l, 22, b ? 8 : 20);
    if (b) { l = label(r, &font_s, MUTE, b); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); lv_obj_set_size(l, width, 24); lv_obj_set_pos(l, 22, 42); }
}
static lv_obj_t *toggle(lv_obj_t *r, bool on, lv_event_cb_t cb, intptr_t arg) {
    lv_obj_t *s = lv_switch_create(r); lv_obj_remove_style_all(s); lv_obj_set_size(s, 76, 42); lv_obj_align(s, LV_ALIGN_RIGHT_MID, -20, 0); lv_obj_set_style_radius(s, 21, 0); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(s, lv_color_hex(0x3A5277), 0);
    lv_obj_set_style_radius(s, 21, LV_PART_INDICATOR); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED); lv_obj_set_style_bg_color(s, GOLD, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_KNOB); lv_obj_set_style_bg_color(s, IVORY, LV_PART_KNOB); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB); lv_obj_set_style_pad_all(s, -5, LV_PART_KNOB);
    if (on) lv_obj_add_state(s, LV_STATE_CHECKED);
    lv_obj_set_ext_click_area(s, 14); lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, (void *)arg); return s;
}
static void ev_slide(lv_event_t *e) { lv_obj_t *s = lv_event_get_target(e); lv_label_set_text_fmt((lv_obj_t *)lv_event_get_user_data(e), "%d%%", (int)lv_slider_get_value(s)); }
static void slider(lv_obj_t *c, const char *name, int lo, int v, lv_event_cb_t cb, intptr_t arg) {
    lv_obj_t *r = row(c, 96); lv_obj_set_pos(label(r, &font_m, IVORY, name), 22, 10); lv_obj_t *n = label(r, &font_m, GOLD, ""); lv_label_set_text_fmt(n, "%d%%", v); lv_obj_align(n, LV_ALIGN_TOP_RIGHT, -24, 10);
    lv_obj_t *s = lv_slider_create(r); lv_obj_remove_style_all(s); lv_obj_set_pos(s, 34, 62); lv_obj_set_size(s, 666, 10); lv_slider_set_range(s, lo, 100); lv_slider_set_value(s, v, LV_ANIM_OFF);
    lv_obj_set_style_radius(s, 5, 0); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(s, lv_color_hex(0x3A5277), 0); lv_obj_set_style_radius(s, 5, LV_PART_INDICATOR); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR); lv_obj_set_style_bg_color(s, GOLD, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_KNOB); lv_obj_set_style_bg_color(s, IVORY, LV_PART_KNOB); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB); lv_obj_set_style_pad_all(s, 12, LV_PART_KNOB); lv_obj_set_ext_click_area(s, 24);
    lv_obj_add_event_cb(s, ev_slide, LV_EVENT_VALUE_CHANGED, n); lv_obj_add_event_cb(s, cb, LV_EVENT_RELEASED, (void *)arg);
}
static void save(void) { app_settings_changed(true); app_tick(plat_now()); }

// ---- home ----
static void ev_lamp(lv_event_t *e) { (void)e; app_lamp_toggle(); }
static void home(void) {
    background(BG_HOME);
    lv_obj_set_pos(w.d1 = label(root, &font_l, IVORY, ""), 30, 20); lv_obj_set_pos(w.d2 = label(root, &font_m, GOLD, ""), 30, 58);
    w.time = label(root, &font_time, IVORY, ""); lv_obj_set_pos(w.time, 24, 112); w.ap = label(root, &font_l, IVORY, "");
    lv_obj_center(image(button(root, 28, 262, 56, 56, 28, TILE, ev_go, PG_MENU), &ic_gear, IVORY));
    lv_obj_t *b = button(root, 98, 262, 56, 56, 28, TILE, ev_lamp, 0); w.lamp = image(b, &ic_lamp, IVORY); lv_obj_center(w.lamp);
    w.ic = image(root, &ic_alarm, GOLD); lv_obj_set_pos(w.ic, 176, 275); lv_obj_set_pos(w.info = label(root, &font_m, MUTE, ""), 214, 274); lv_label_set_long_mode(w.info, LV_LABEL_LONG_DOT); lv_obj_set_size(w.info, 300, 34);
    w.x2 = image(root, &ar_salam, GOLD); lv_obj_align(w.x2, LV_ALIGN_CENTER, 256, 186 - 240); w.n_ar = image(root, &ar_fajr_m, GOLD); w.n_en = label(root, &font_l, IVORY, ""); w.n_t = label(root, &font_xl, IVORY, ""); w.n_in = label(root, &font_m, GOLD, "");
    for (int i = 0; i < 6; i++) {
        int cx = 16 + i * 1284 / 10 + 61; w.hl[i] = image(root, &arch_card, GOLD); lv_obj_set_pos(w.hl[i], cx - 61, 334); w.c_ar[i] = image(root, AR_S[i], GOLD); lv_obj_set_pos(w.c_ar[i], cx - AR_S[i]->header.w / 2, 358);
        w.c_en[i] = label(root, &font_s, IVORY, app_prayer_name(i)); lv_obj_align(w.c_en[i], LV_ALIGN_TOP_MID, cx - 400, 400); w.c_t[i] = label(root, &font_m, IVORY, "");
    }
}
static void put(lv_obj_t *l, const char *t) { if (strcmp(lv_label_get_text(l), t)) lv_label_set_text(l, t); }
static void home_update(const status_t *s, time_t now) {
    char a[64], ap[4]; struct tm t; localtime_r(&now, &t);
    if (!plat_time_ok()) { put(w.time, "-:--"); put(w.ap, ""); put(w.d1, "Waiting for the time"); put(w.d2, "Connect Wi-Fi, or pair a phone"); }
    else {
        clock_text(now, a, sizeof a, ap); put(w.time, a); put(w.ap, ap); lv_obj_align_to(w.ap, w.time, LV_ALIGN_OUT_RIGHT_BOTTOM, 10, -4);
        strftime(a, sizeof a, "%A", &t); size_t k = strlen(a); char mo[16]; strftime(mo, sizeof mo, "%B", &t); bool us = !strcmp(S.country, "US") || !strcmp(S.country, "CA") || !strcmp(S.country, "PH"); if (us) snprintf(a + k, sizeof a - k, ", %s %d", mo, t.tm_mday); else snprintf(a + k, sizeof a - k, " %d %s", t.tm_mday, mo); put(w.d1, a); snprintf(a, sizeof a, "%d %s %d", s->hijri.day, HIJRI_MONTHS[(s->hijri.month + 11) % 12], s->hijri.year); put(w.d2, a);
    }
    // one line of news: snooze, next alarm, or what still needs doing
    const lv_image_dsc_t *ic = &ic_alarm; a[0] = 0; plat_wifi_t wf; plat_wifi_get(&wf);
    if (s->snooze_until) { char b[16]; clock_text(s->snooze_until, b, sizeof b, NULL); snprintf(a, sizeof a, "Snoozing until %s", b); }
    else if (!s->have_times) { ic = &ic_gear; snprintf(a, sizeof a, "Choose your city"); }
    else {
        int best = 99999, at = 0; int nowm = t.tm_hour * 60 + t.tm_min; app_lock();
        for (int i = 0; i < ALARMS; i++) { const alarm_set_t *q = &S.alarm[i]; if (!q->on || q->mode != ALARM_CLOCK || q->ramadan) continue; for (int d = 0; d < 8; d++) { int m = d * 1440 + q->hh * 60 + q->mm - nowm; if (m > 0 && (!q->days || (q->days >> (t.tm_wday + d) % 7 & 1))) { if (m < best) { best = m; at = q->hh * 60 + q->mm; } break; } } }
        app_unlock();
        if (best < 1440) { int h = at / 60; if (S.h24) snprintf(a, sizeof a, "Alarm %d:%02d", h, at % 60); else snprintf(a, sizeof a, "Alarm %d:%02d %s", h % 12 ? h % 12 : 12, at % 60, h < 12 ? "AM" : "PM"); }
        else if (wf.mode != 2) { ic = &ic_wifioff; snprintf(a, sizeof a, "No Wi-Fi"); }
    }
    put(w.info, a); if (*a) lv_obj_remove_flag(w.ic, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(w.ic, LV_OBJ_FLAG_HIDDEN);
    if (lv_image_get_src(w.ic) != ic) lv_image_set_src(w.ic, ic);
    lv_obj_set_style_image_recolor(w.lamp, s->lamp ? GOLD : IVORY, 0);
    bool ok = s->have_times && s->next >= 0 && plat_time_ok(); lv_obj_t *n[] = { w.n_ar, w.n_en, w.n_t, w.n_in }; for (int i = 0; i < 4; i++) if (ok) lv_obj_remove_flag(n[i], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(n[i], LV_OBJ_FLAG_HIDDEN);
    if (ok) lv_obj_add_flag(w.x2, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(w.x2, LV_OBJ_FLAG_HIDDEN);
    if (ok) {
        if (lv_image_get_src(w.n_ar) != AR_M[s->next]) lv_image_set_src(w.n_ar, AR_M[s->next]);
        lv_obj_align(w.n_ar, LV_ALIGN_CENTER, 256, 146 - 240); put(w.n_en, app_prayer_name(s->next)); lv_obj_align(w.n_en, LV_ALIGN_TOP_MID, 256, 184); clock_text(s->next_at, a, sizeof a, NULL); put(w.n_t, a); lv_obj_align(w.n_t, LV_ALIGN_TOP_MID, 256, 219); span(a, sizeof a, (int)(s->next_at - now)); put(w.n_in, a); lv_obj_align(w.n_in, LV_ALIGN_TOP_MID, 256, 268);
    }
    for (int i = 0; i < 6; i++) {
        bool next = ok && s->next == i && s->next_at == s->t[i], past = ok && s->t[i] <= now, muted = i != 1 && !S.p[i ? i - 1 : 0].on; lv_color_t c = next ? LAPIS : past ? MUTE : IVORY;
        if (next) lv_obj_remove_flag(w.hl[i], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(w.hl[i], LV_OBJ_FLAG_HIDDEN);
        if (ok) { clock_text(s->t[i], a, sizeof a, NULL); if (muted) strcpy(a + strlen(a), ""); } else strcpy(a, "--:--");
        put(w.c_t[i], a); lv_obj_align(w.c_t[i], LV_ALIGN_TOP_MID, 16 + i * 1284 / 10 + 61 - 400, 426);
        lv_obj_set_style_text_color(w.c_t[i], c, 0); lv_obj_set_style_text_color(w.c_en[i], c, 0); lv_obj_set_style_image_recolor(w.c_ar[i], next ? LAPIS : GOLD, 0); lv_obj_set_style_opa(w.c_ar[i], past || muted ? 130 : 255, 0);
        lv_obj_set_style_text_decor(w.c_en[i], muted ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE, 0);
    }
}

// ---- night and dawn ----
static void ev_wake(lv_event_t *e) { (void)e; go(PG_HOME); }
static void plain(lv_color_t c) { lv_obj_t *b = box(root, 0, 0, 800, 480); lv_obj_set_style_bg_color(b, c, 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0); lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(b, ev_wake, LV_EVENT_CLICKED, NULL); w.x1 = b; }
static void night(void) { plain(lv_color_black()); w.time = label(root, &font_time, lv_color_hex(0xB06A28), ""); w.d1 = label(root, &font_m, lv_color_hex(0x7A4C22), ""); }
static void night_update(const status_t *s, time_t now) {
    char a[64], b[16], ap[4]; clock_text(now, a, sizeof a, ap); put(w.time, plat_time_ok() ? a : "-:--"); lv_obj_align(w.time, LV_ALIGN_CENTER, 0, -26);
    if (s->have_times && s->next >= 0) { clock_text(s->next_at, b, sizeof b, NULL); snprintf(a, sizeof a, "%s %s", app_prayer_name(s->next), b); } else a[0] = 0;
    put(w.d1, a); lv_obj_align(w.d1, LV_ALIGN_CENTER, 0, 92);
}
static uint16_t *sky; static int sky_step;
static void paint_sky(lv_color_t a, lv_color_t b) {  // ordered dither, so the colours blend without stripes
    static const uint8_t M[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    for (int y = 0; y < 480; y++) {
        int r = (a.red * (479 - y) + b.red * y) * 16 / 479, g = (a.green * (479 - y) + b.green * y) * 16 / 479, u = (a.blue * (479 - y) + b.blue * y) * 16 / 479; uint16_t c[4];
        for (int x = 0; x < 4; x++) { int d = M[y & 3][x], R = (r + d * 8) >> 7, G = (g + d * 4) >> 6, B = (u + d * 8) >> 7; c[x] = (uint16_t)((R > 31 ? 31 : R) << 11 | (G > 63 ? 63 : G) << 5 | (B > 31 ? 31 : B)); }
        uint16_t *p = sky + y * 800; for (int x = 0; x < 800; x += 4) memcpy(p + x, c, 8);
    }
}
static void dawn(void) {
    static lv_image_dsc_t d; plain(lv_color_black()); if (!sky) sky = plat_big_alloc(800 * 480 * 2);
    sky_step = -1; if (sky) { d = (lv_image_dsc_t){ .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = 800, .h = 480, .stride = 1600 }, .data_size = 800 * 480 * 2, .data = (uint8_t *)sky }; memset(sky, 0, 800 * 480 * 2); w.x3 = image(w.x1, &d, IVORY); }
    w.time = label(root, &font_time, IVORY, ""); w.d1 = label(root, &font_l, IVORY, ""); }
static lv_color_t ramp(float d, const uint32_t *c, int n) { float x = d * (n - 1); int i = (int)x; if (i >= n - 1) return lv_color_hex(c[n - 1]); return lv_color_mix(lv_color_hex(c[i + 1]), lv_color_hex(c[i]), (uint8_t)((x - i) * 255)); }
static void dawn_update(const status_t *s, time_t now) {
    static const uint32_t TOP[] = { 0x02030A, 0x0B1230, 0x2B2A5A, 0x6A5A8C, 0x9DB4D8, 0xDCEBF7 }, LOW[] = { 0x0A0608, 0x3A1220, 0x9A3A2C, 0xE5823C, 0xFFC56E, 0xFFF1D0 }; char a[64], b[16], ap[4];
    int step = (int)(s->dawn * 200); if (sky && step != sky_step) { sky_step = step; paint_sky(ramp(s->dawn, TOP, 6), ramp(s->dawn, LOW, 6)); lv_obj_invalidate(w.x3); }
    lv_color_t c = s->dawn > 0.72f ? LAPIS : IVORY; lv_obj_set_style_text_color(w.time, c, 0); lv_obj_set_style_text_color(w.d1, c, 0);
    clock_text(now, a, sizeof a, ap); put(w.time, a); lv_obj_align(w.time, LV_ALIGN_CENTER, 0, -30); clock_text(s->t[P_FAJR], b, sizeof b, NULL); snprintf(a, sizeof a, now < s->t[P_FAJR] ? "Fajr at %s" : "Good morning", b); put(w.d1, a); lv_obj_align(w.d1, LV_ALIGN_CENTER, 0, 92);
}

// ---- azan, alarm, notice ----
static void ev_stop(lv_event_t *e) { app_stop_button((intptr_t)lv_event_get_user_data(e) != 0); }
static void call(const status_t *s) {
    background(BG_AZAN); char a[96], b[16]; int p = six(s->which); clock_text(s->state == S_AZAN && s->have_times ? s->t[p] : plat_now(), b, sizeof b, NULL);
    if (s->state == S_ALARM) {
        app_lock(); snprintf(a, sizeof a, "%s", S.alarm[s->which].label[0] ? S.alarm[s->which].label : "Alarm"); int sn = S.snooze; app_unlock();
        w.time = label(root, &font_time, IVORY, ""); lv_obj_t *l = label(root, &font_l, GOLD, a); lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 252);
        lv_obj_t *x = button(root, 212, 306, 376, 74, 37, GOLD, ev_stop, 0); lv_obj_t *t = label(x, &font_l, LAPIS, ""); lv_label_set_text_fmt(t, "Snooze %d min", sn); lv_obj_center(t); x = button(root, 300, 398, 200, 64, 32, TILE, ev_stop, 1); lv_obj_center(label(x, &font_l, IVORY, "Stop")); return;
    }
    lv_obj_align(image(root, AR_L[p], GOLD), LV_ALIGN_CENTER, 0, 166 - 240);
    if (s->state == S_NOTICE) { app_lock(); snprintf(a, sizeof a, "%s in %d minutes", app_prayer_name(p), S.p[s->which].pre); app_unlock(); lv_obj_align(label(root, &font_xl, IVORY, a), LV_ALIGN_TOP_MID, 0, 262); }
    else {
        snprintf(a, sizeof a, "%s  %s", app_prayer_name(p), b); lv_obj_align(label(root, &font_xl, IVORY, a), LV_ALIGN_TOP_MID, 0, 252); lv_obj_t *l = label(root, &font_m, MUTE, s->title); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); lv_obj_set_size(l, 440, 34); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 306);
        w.bar = lv_bar_create(root); lv_obj_remove_style_all(w.bar); lv_obj_set_size(w.bar, 360, 5); lv_obj_align(w.bar, LV_ALIGN_TOP_MID, 0, 350); lv_bar_set_range(w.bar, 0, 1000); lv_obj_set_style_bg_opa(w.bar, 60, 0); lv_obj_set_style_bg_color(w.bar, IVORY, 0); lv_obj_set_style_radius(w.bar, 3, 0); lv_obj_set_style_radius(w.bar, 3, LV_PART_INDICATOR); lv_obj_set_style_bg_opa(w.bar, LV_OPA_COVER, LV_PART_INDICATOR); lv_obj_set_style_bg_color(w.bar, GOLD, LV_PART_INDICATOR);
    }
    lv_obj_t *x = button(root, 290, 378, 220, 74, 37, GOLD, ev_stop, 1); lv_obj_center(label(x, &font_l, LAPIS, "Stop"));
}
static void call_update(const status_t *s, time_t now) { (void)s; if (w.time) { char a[16], ap[4]; clock_text(now, a, sizeof a, ap); put(w.time, a); lv_obj_align(w.time, LV_ALIGN_TOP_MID, 0, 110); } if (w.bar) lv_bar_set_value(w.bar, (int)(player_pos() * 1000), LV_ANIM_OFF); }

// ---- menus ----
static void menu(void) {
    header("Settings", PG_HOME); static const struct { const char *t; const lv_image_dsc_t *i; int p; } M[] = { { "Volume", &ic_sound, PG_VOLUME }, { "Azans", &ic_note, PG_AZANS }, { "Prayers", &ic_bell, PG_PRAYERS }, { "Screen and lamp", &ic_sun, PG_SCREEN }, { "Phone setup", &ic_phone, PG_PHONE }, { "Software", &ic_chip, PG_SOFT } };
    for (int i = 0; i < 6; i++) { lv_obj_t *b = button(root, 24 + i % 3 * 254, 92 + i / 3 * 188, 244, 176, 22, TILE, ev_go, M[i].p); lv_obj_align(image(b, M[i].i, GOLD), LV_ALIGN_CENTER, 0, -24); lv_obj_align(label(b, &font_m, IVORY, M[i].t), LV_ALIGN_CENTER, 0, 42); }
}
static void ev_vol(lv_event_t *e) {
    int k = (int)(intptr_t)lv_event_get_user_data(e), v = lv_slider_get_value(lv_event_get_target(e)); app_lock();
    if (k == 0) S.p[0].vol = v; else if (k == 1) for (int i = 1; i < 5; i++) S.p[i].vol = v; else for (int i = 0; i < ALARMS; i++) S.alarm[i].vol = v;
    app_unlock(); save(); app_test("", v);
}
static void volume(void) { header("Volume", PG_MENU); lv_obj_t *c = rows(92); slider(c, "Fajr azan", 1, S.p[0].vol, ev_vol, 0); slider(c, "Other azans", 1, S.p[1].vol, ev_vol, 1); slider(c, "Alarms", 1, S.alarm[0].vol, ev_vol, 2); lv_obj_t *l = label(c, &font_s, MUTE, "Let go of a slider to hear that loudness."); lv_obj_set_style_pad_left(l, 22, 0); }
static void ev_pray(lv_event_t *e) { int i = (int)(intptr_t)lv_event_get_user_data(e); app_lock(); S.p[i].on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED); app_unlock(); save(); redraw_key = 0; }
static void ev_pick_open(lv_event_t *e) { pick_for = (int)(intptr_t)lv_event_get_user_data(e); go(PG_PICK); }
static void prayers(void) {
    header("Prayers", PG_MENU); lv_obj_t *c = rows(92); azan_t a;
    for (int i = 0; i < 5; i++) { lv_obj_t *r = row(c, 74); lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, ev_pick_open, LV_EVENT_CLICKED, (void *)(intptr_t)i); two_lines(r, app_prayer_name(six(i)), S.p[i].on ? azan_for(i, &a) ? a.title : "Chime" : "Silent", 560); toggle(r, S.p[i].on, ev_pray, i); }
}
static void ev_pick(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e); azan_t a; bool ok = i >= 0 && lib_get(i, &a); app_lock(); strcpy(S.p[pick_for].azan, ok ? a.file : ""); int v = S.p[pick_for].vol; app_unlock(); save(); if (ok) app_test(a.file, v);
    redraw_key = 0;
}
static void pick(void) {
    char t[48]; snprintf(t, sizeof t, "Azan for %s", app_prayer_name(six(pick_for))); header(t, PG_PRAYERS); lv_obj_t *c = rows(92); azan_t a;
    for (int i = -1; i < 0 || lib_get(i, &a); i++) { lv_obj_t *r = row(c, 74); lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, ev_pick, LV_EVENT_CLICKED, (void *)(intptr_t)i); two_lines(r, i < 0 ? "Choose for me" : a.title, i < 0 ? "The first one that suits this prayer" : a.fajr ? "Fajr azan" : NULL, 600); if (i < 0 ? !S.p[pick_for].azan[0] : !strcmp(S.p[pick_for].azan, a.file)) lv_obj_align(image(r, &ic_tick, GOLD), LV_ALIGN_RIGHT_MID, -26, 0); }
}
static void ev_play(lv_event_t *e) { azan_t a; if (app_status().state == S_TEST) app_stop_button(true); else if (lib_get((int)(intptr_t)lv_event_get_user_data(e), &a)) app_test(a.file, S.p[a.fajr ? 0 : 1].vol); redraw_key = 0; }
static void job_row(lv_obj_t *c) { job_t j = lib_job(); if (!j.busy || !*j.title) return; lv_obj_t *r = row(c, 74); char m[128]; snprintf(m, sizeof m, "%s, %d%%", j.msg, j.pct); two_lines(r, j.title, m, 690); }
static void azans(void) {
    header("Azans", PG_MENU); lv_obj_t *b = button(root, 576, 16, 200, 56, 28, GOLD, ev_go, PG_MORE); lv_obj_center(label(b, &font_m, LAPIS, "Get more")); lv_obj_t *c = rows(92); azan_t a; status_t s = app_status(); job_row(c);
    for (int i = 0; lib_get(i, &a); i++) { lv_obj_t *r = row(c, 74); char m[64]; snprintf(m, sizeof m, "%d:%02d%s%s", a.secs / 60, a.secs % 60, a.fajr ? ", for Fajr" : "", a.sd ? ", on the card" : ""); two_lines(r, a.title, m, 590); lv_obj_t *p = button(r, 650, 9, 64, 56, 28, lv_color_hex(0x2A4C80), ev_play, i); lv_obj_center(image(p, s.state == S_TEST && !strcmp(s.title, a.title) ? &ic_stop : &ic_play, GOLD)); }
    if (!lib_count()) { lv_obj_t *r = row(c, 74); two_lines(r, "No recordings yet", "The clock plays a soft chime until you get one", 690); }
}
static void ev_get(lv_event_t *e) { const catalog_t *q = &CATALOG[(intptr_t)lv_event_get_user_data(e)]; char err[96]; lib_download(q->url, q->title, q->fajr, err, sizeof err); redraw_key = 0; }
static void more(void) {
    header("Get an azan", PG_AZANS); lv_obj_t *c = rows(92); job_t j = lib_job(); plat_wifi_t wf; plat_wifi_get(&wf);
    if (wf.mode != 2) { lv_obj_t *r = row(c, 74); two_lines(r, "Not on Wi-Fi", "Open Phone setup to connect the clock first", 690); }
    else if (!j.busy && !j.ok && *j.msg) { lv_obj_t *r = row(c, 74); two_lines(r, j.title, j.msg, 690); }
    for (int i = 0; i < CATALOG_COUNT; i++) {
        const catalog_t *q = &CATALOG[i]; bool mine = j.busy && !strcmp(j.title, q->title); lv_obj_t *r = row(c, 74); char m[128];
        if (mine) snprintf(m, sizeof m, "%s, %d%%", j.msg, j.pct); else snprintf(m, sizeof m, "%d:%02d, %.1f MB%s", q->secs / 60, q->secs % 60, q->size / 1e6, q->fajr ? ", for Fajr" : "");
        two_lines(r, q->title, m, 590); if (lib_has_title(q->title)) lv_obj_align(image(r, &ic_tick, GOLD), LV_ALIGN_RIGHT_MID, -36, 0); else if (!mine) { lv_obj_t *b = button(r, 650, 9, 64, 56, 28, lv_color_hex(0x2A4C80), ev_get, i); lv_obj_center(image(b, &ic_down, GOLD)); if (j.busy) lv_obj_set_style_opa(b, 90, 0); }
    }
}
static void ev_bright(lv_event_t *e) { int k = (int)(intptr_t)lv_event_get_user_data(e), v = lv_slider_get_value(lv_event_get_target(e)); app_lock(); if (k) S.bright_night = v; else S.bright_day = v; app_unlock(); save(); }
static void ev_flag(lv_event_t *e) { bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED); app_lock(); *(bool *)lv_event_get_user_data(e) = on; app_unlock(); save(); }
static void screen(void) {
    header("Screen and lamp", PG_MENU); lv_obj_t *c = rows(92); slider(c, "Brightness by day", 5, S.bright_day, ev_bright, 0); slider(c, "Brightness at night", 0, S.bright_night, ev_bright, 1);
    const struct { const char *a, *b; bool *v; } F[] = { { "Dawn light", "Screen and lamp brighten slowly before Fajr", &S.dawn }, { "Lamp glows with the azan", NULL, &S.azan_light }, { "Start azans softly", NULL, &S.fade }, { "24-hour time", NULL, &S.h24 } };
    for (int i = 0; i < 4; i++) { lv_obj_t *r = row(c, 74); two_lines(r, F[i].a, F[i].b, 600); toggle(r, *F[i].v, ev_flag, (intptr_t)F[i].v); }
}
static void ev_hotspot(lv_event_t *e) { (void)e; plat_hotspot(); redraw_key = 0; }
static char code_now[7];
static void phone(void) {
    plat_wifi_t f; plat_wifi_get(&f); header("Phone setup", PG_MENU); char q[160], t[400]; bool ap = f.mode == 3; phone_t ph[PHONES]; int n = pair_list(ph);
    pair_show(code_now); lv_obj_t *b;
    if (ap) { snprintf(q, sizeof q, "WIFI:T:WPA;S:%s;P:%s;;", f.ssid, f.pass); snprintf(t, sizeof t, "1. Point your phone's camera here to join the clock's Wi-Fi.\n    Name: %s\n    Password: %s\n2. Open the Azan Clock app, or\n    http://%s in your browser.\n3. Type this code:", f.ssid, f.pass, f.ip); }
    else if (f.mode == 2) { snprintf(q, sizeof q, "http://%s/#code=%s", f.ip, code_now); snprintf(t, sizeof t, "In the Azan Clock app, tap Scan and point your phone here.\nYour phone has to be on %s.\n\nNo app? Use your phone's camera.\n\nIf it asks for a code:", f.ssid); }
    else { snprintf(q, sizeof q, "http://%s", f.host); snprintf(t, sizeof t, "Connecting to %s...\n\nIf this takes more than a minute, choose Change Wi-Fi.", f.ssid); }
    b = box(root, 30, 100, 268, 268); lv_obj_set_style_bg_color(b, IVORY, 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0); lv_obj_set_style_radius(b, 18, 0); lv_obj_t *c = lv_qrcode_create(b); lv_qrcode_set_size(c, 232); lv_qrcode_set_dark_color(c, LAPIS); lv_qrcode_set_light_color(c, IVORY); lv_qrcode_update(c, q, strlen(q)); lv_obj_center(c);
    lv_obj_t *l = label(root, &font_m, IVORY, t); lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP); lv_obj_set_width(l, 452); lv_obj_set_pos(l, 324, 92);
    if (ap || f.mode == 2) { char d[32]; if (*code_now) snprintf(d, sizeof d, "%.3s %.3s", code_now, code_now + 3); else strcpy(d, "Wait a minute"); lv_obj_update_layout(l); lv_obj_set_pos(label(root, &font_l, GOLD, d), 324, 92 + lv_obj_get_height(l) + 10); }
    if (!ap) { b = button(root, 30, 392, 268, 60, 30, TILE, ev_hotspot, 0); lv_obj_center(label(b, &font_m, IVORY, "Change Wi-Fi")); }
    if (n) { snprintf(t, sizeof t, "Paired phones (%d)", n); b = button(root, 324, 392, 300, 60, 30, TILE, ev_go, PG_PHONES); lv_obj_center(label(b, &font_m, IVORY, t)); }
}
static char forget[9];  // tapped once, waiting for the second tap
static void ev_forget(lv_event_t *e) { phone_t ph[PHONES]; int n = pair_list(ph), i = (int)(intptr_t)lv_event_get_user_data(e); if (i < n) { if (!strcmp(forget, ph[i].id)) { pair_remove(forget); forget[0] = 0; } else strcpy(forget, ph[i].id); } redraw_key = 0; }
static void phones(void) {
    header("Paired phones", PG_PHONE); lv_obj_t *c = rows(92); phone_t ph[PHONES]; int n = pair_list(ph);
    for (int i = 0; i < n; i++) { lv_obj_t *r = row(c, 74); two_lines(r, ph[i].name, NULL, 500); bool ask = !strcmp(forget, ph[i].id); lv_obj_t *b = button(r, 544, 9, 172, 56, 28, ask ? GOLD : lv_color_hex(0x2A4C80), ev_forget, i); lv_obj_center(label(b, &font_m, ask ? LAPIS : IVORY, ask ? "Tap again" : "Remove")); }
    if (!n) { lv_obj_t *r = row(c, 74); two_lines(r, "No phones are paired", "Go back for the code that pairs one", 690); }
}
static bool reset_asked;
static void ev_reset(lv_event_t *e) { (void)e; if (reset_asked) app_reset(); reset_asked = true; redraw_key = 0; }
static void soft(void) {
    header("Software", PG_MENU); plat_wifi_t f; plat_wifi_get(&f); lv_obj_t *c = rows(92), *r = row(c, 74); char m[128]; bool sd = plat_dir(true) != NULL; update_t u = update_status();
    two_lines(r, "Azan clock " CLOCK_VERSION, f.mode == 2 ? f.ip : "Not on Wi-Fi", 690);
    if (u.busy && u.pct < 100) snprintf(m, sizeof m, "%s, %d%%", u.msg, u.pct); else strcpy(m, *u.msg ? u.msg : "They come through the Azan Clock app"); r = row(c, 74); two_lines(r, "Updates", m, 690);
    r = row(c, 74); snprintf(m, sizeof m, "%.1f MB free of %.1f MB", plat_free(sd) / 1e6, plat_total(sd) / 1e6); two_lines(r, sd ? "microSD card" : "Room for recordings", m, 690);
    r = row(c, 74); two_lines(r, "Reset this clock", "Forgets Wi-Fi, paired phones and settings. Azans stay.", 510); lv_obj_t *b = button(r, 544, 9, 172, 56, 28, reset_asked ? GOLD : lv_color_hex(0x2A4C80), ev_reset, 0); lv_obj_center(label(b, &font_m, reset_asked ? LAPIS : IVORY, reset_asked ? "Tap again" : "Reset"));
}

// ---- which page, and when ----
static void draw(void) {
    int32_t y = 0; lv_obj_t *last = lv_obj_get_child(root, -1); bool same = page == (int)(intptr_t)lv_obj_get_user_data(root); if (same && last) y = lv_obj_get_scroll_y(last);
    lv_obj_clean(root); memset(&w, 0, sizeof w); lv_obj_set_user_data(root, (void *)(intptr_t)page); status_t s = app_status();
    switch (page) { case PG_HOME: home(); break; case PG_NIGHT: night(); break; case PG_DAWN: dawn(); break; case PG_CALL: call(&s); break; case PG_MENU: menu(); break; case PG_VOLUME: volume(); break; case PG_PRAYERS: prayers(); break; case PG_PICK: pick(); break; case PG_AZANS: azans(); break; case PG_MORE: more(); break; case PG_SCREEN: screen(); break; case PG_PHONE: phone(); break; case PG_PHONES: phones(); break; case PG_SOFT: soft(); break; }
    last = lv_obj_get_child(root, -1); if (y && last) { lv_obj_update_layout(root); lv_obj_scroll_to_y(last, y, LV_ANIM_OFF); }
}
static void go(int p) { page = p; reset_asked = false; redraw_key = 0; draw(); ui_tick(); }
// Some pages show things that change by themselves. This number changes when they need drawing again.
static uint32_t key(const status_t *s) {
    job_t j = lib_job(); plat_wifi_t f; plat_wifi_get(&f); uint32_t k = 1 + (uint32_t)page * 7;
    if (page == PG_AZANS) k += (uint32_t)(lib_count() * 100 + (s->state == S_TEST) * 7919 + j.busy * 50021 + j.pct * 131); else if (page == PG_MORE) k += (uint32_t)(lib_count() * 100 + j.busy * 50021 + j.pct * 131 + f.mode * 17 + j.done * 7);
    else if (page == PG_PHONE || page == PG_PHONES) { char c[7] = "0"; phone_t ph[PHONES]; if (page == PG_PHONE) pair_show(c); k += (uint32_t)f.mode * 1009 + (uint32_t)strlen(f.ip) * 31 + (uint32_t)pair_list(ph) * 7 + (uint32_t)atoi(c) * 97; }
    else if (page == PG_SOFT) { update_t u = update_status(); k += (uint32_t)f.mode + u.busy * 13u + (uint32_t)u.pct * 131 + (uint32_t)strlen(u.msg) * 104729; } else if (page == PG_CALL) k += (uint32_t)s->since * 3 + (uint32_t)s->state; else if (page == PG_PICK || page == PG_PRAYERS) k += (uint32_t)lib_count();
    return k;
}
void ui_tick(void) {
    status_t s = app_status(); time_t now = plat_now(); uint32_t idle = (lv_tick_get() - touched) / 1000; int want = page; plat_wifi_t f; plat_wifi_get(&f);
    bool ringing = s.state == S_AZAN || s.state == S_ALARM || s.state == S_NOTICE;
    if (ringing) want = PG_CALL;
    else if (page == PG_CALL || page == PG_NONE) want = PG_HOME;
    else if (page >= PG_MENU && idle > 90 && !(page == PG_PHONE && f.mode == 3)) want = PG_HOME;
    if (want == PG_HOME || want == PG_NIGHT || want == PG_DAWN) want = idle < 15 && page == PG_HOME ? PG_HOME : s.dawn > 0 && s.dawn < 1 ? PG_DAWN : s.night && idle >= 15 ? PG_NIGHT : PG_HOME;
    if (!setup_seen && !ringing && f.mode == 3 && !s.have_times) { setup_seen = true; want = PG_PHONE; }  // first start
    if (want != page) { if (page == PG_DAWN) { lv_obj_clean(root); free(sky); sky = NULL; } page = want; redraw_key = 0; reset_asked = false; }
    uint32_t k = key(&s); if (k != redraw_key) { draw(); redraw_key = k; }
    if (page == PG_HOME) home_update(&s, now); else if (page == PG_NIGHT) night_update(&s, now); else if (page == PG_DAWN) dawn_update(&s, now); else if (page == PG_CALL) call_update(&s, now);
}
int ui_backlight(void) {
    status_t s = app_status(); uint32_t idle = (lv_tick_get() - touched) / 1000; int d = S.bright_day, n = S.bright_night;
    if (page == PG_DAWN) return n + (int)((100 - n) * s.dawn);
    if (s.state != S_IDLE || !s.night) return s.state != S_IDLE && d < 60 ? 60 : d;
    return idle < 15 || page >= PG_MENU ? (n > 45 ? n : 45) : n;
}
void ui_note_touch(void) { touched = lv_tick_get(); }
void ui_init(void) {
    lv_obj_t *s = lv_screen_active(); lv_obj_remove_style_all(s); lv_obj_set_style_bg_color(s, lv_color_black(), 0); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0); lv_obj_set_style_text_font(s, &font_m, 0);
    root = box(s, 0, 0, 800, 480); touched = lv_tick_get(); page = PG_NONE; ui_tick();
}
void ui_show(const char *p) { static const char *const N[] = { "", "home", "night", "dawn", "call", "menu", "volume", "prayers", "pick", "azans", "more", "screen", "phone", "phones", "soft" }; ui_note_touch(); for (int i = 1; i < 15; i++) if (!strcmp(N[i], p)) go(i); }
