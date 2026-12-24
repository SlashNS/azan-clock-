// Decides what happens when: azans, alarms, notices, dawn light, night mode
#include "app.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "secure.h"

settings_t S;
static status_t st; static pthread_mutex_t mx; static time_t last, dawn_off; static bool dirty = true, dawn_light;
static time_t days[3][P_COUNT]; static bool have[3];  // yesterday, today, tomorrow

void app_lock(void) { pthread_mutex_lock(&mx); }
void app_unlock(void) { pthread_mutex_unlock(&mx); }
status_t app_status(void) { app_lock(); status_t s = st; app_unlock(); return s; }
const char *app_prayer_name(int i) { static const char *const N[] = { "Fajr", "Sunrise", "Dhuhr", "Asr", "Maghrib", "Isha" }; return i >= 0 && i < P_COUNT ? N[i] : ""; }
static int six(int p5) { return p5 ? p5 + 1 : 0; }  // prayer 0..4 -> P_*

void app_settings_changed(bool save) {
    app_lock(); setenv("TZ", S.tz, 1); tzset(); dirty = true; char *j = save ? settings_to_json(&S) : NULL; app_unlock();
    if (j) { plat_save("settings", j); free(j); }
}
void app_reset(void) { plat_forget(); plat_restart(); }
void app_init(void) {
    pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(&mx, &a);
    settings_defaults(&S); char *j = plat_load("settings"); if (j) settings_from_json(&S, j);
    free(j); app_settings_changed(false); lib_init(); player_init(); secure_init(); update_init();
}

static prayer_config_t config(void) {
    prayer_config_t c = { .lat = S.lat, .lon = S.lon, .method = prayer_method_find(S.method), .fajr_angle = S.fajr_angle, .isha_angle = S.isha_angle, .isha_min = S.isha_min, .hanafi = S.hanafi, .high_lat = S.high_lat, .hijri_adj = S.hijri_adj };
    memcpy(c.adj, S.adj, sizeof c.adj); return c;
}
static void compute_days(const struct tm *t) {
    prayer_config_t c = config(); int32_t n = days_from_civil(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    for (int i = 0; i < 3; i++) { int y, m, d; civil_from_days(n + i - 1, &y, &m, &d); have[i] = S.located && prayer_times(&c, y, m, d, days[i]); }
    st.y = t->tm_year + 1900; st.m = t->tm_mon + 1; st.d = t->tm_mday; st.have_times = have[1]; memcpy(st.t, days[1], sizeof st.t); st.next_fajr = have[2] ? days[2][0] : 0;
}

static void play(const azan_t *a, int vol, int fade, int repeat) {
    char p[200]; bool ok = a && lib_path(a, p, sizeof p);
    snprintf(st.title, sizeof st.title, "%s", ok ? a->title : "Chime"); player_play(ok ? p : NULL, ok && S.level ? a->gain : 0, vol, fade, repeat);
}
static void begin(int state, int which, time_t now) { st.state = state; st.which = which; st.since = now; }
static void start_azan(int p, time_t now) { azan_t a; bool ok = azan_for(p, &a); begin(S_AZAN, p, now); play(ok ? &a : NULL, S.p[p].vol, S.fade ? (p ? 6 : 12) : 0, 0); }
static void start_alarm(int i, time_t now) { azan_t a; bool ok = lib_find(S.alarm[i].sound, &a); begin(S_ALARM, i, now); st.snooze_until = 0; play(ok ? &a : NULL, S.alarm[i].vol, 20, 600); }

void app_test(const char *file, int vol) {
    azan_t a; bool ok = lib_find(file, &a); app_lock();
    if (st.state != S_AZAN && st.state != S_ALARM) { begin(S_TEST, 0, plat_now()); play(ok ? &a : NULL, vol, 0, 9); }
    app_unlock();
}
void app_lamp_toggle(void) { app_lock(); if (dawn_light) { dawn_light = false; dawn_off = st.t[P_FAJR] + 3600; st.lamp_user = 0; } else st.lamp_user = (st.lamp_user + 1) % 3; app_unlock(); }
void app_stop_button(bool long_press) {
    app_lock(); time_t now = plat_now();
    if (st.state == S_ALARM) { player_stop(); if (!long_press) { st.snooze_until = now + S.snooze * 60; st.snooze_which = st.which; } st.state = S_IDLE; }
    else if (st.state != S_IDLE) { player_stop(); st.state = S_IDLE; }
    else if (long_press && st.snooze_until) st.snooze_until = 0;
    else if (!long_press) app_lamp_toggle();
    app_unlock();
}

void app_tick(time_t now) {
    if (!plat_time_ok()) return;
    app_lock(); struct tm t; localtime_r(&now, &t);
    if (dirty || t.tm_mday != st.d || t.tm_mon + 1 != st.m || t.tm_year + 1900 != st.y) { compute_days(&t); dirty = false; }
    // After a power cut or a corrected clock, don't replay what was missed
    if (!last || now < last || now - last > 90) last = now - 1;
#define DUE(x) ((x) > last && (x) <= now)

    if (st.state != S_IDLE && !player_busy()) st.state = S_IDLE;
    if (now != last) {
        for (int i = 0; i < ALARMS; i++) {
            const alarm_set_t *a = &S.alarm[i]; if (!a->on) continue;
            bool due = false;
            if (a->mode == ALARM_BEFORE_FAJR) { for (int k = 0; k < 3; k++) if (have[k] && DUE(days[k][P_FAJR] - a->before * 60)) { int y, m, d; civil_from_days(days_from_civil(st.y, st.m, st.d) + k - 1, &y, &m, &d); due = !a->ramadan || hijri_from_date(y, m, d, S.hijri_adj).month == 9; } }
            else for (time_t q = (last / 60 + 1) * 60; q <= now; q += 60) { struct tm u; localtime_r(&q, &u); if (u.tm_hour == a->hh && u.tm_min == a->mm && (!a->days || (a->days >> u.tm_wday & 1))) due = !a->ramadan || hijri_from_date(u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, S.hijri_adj).month == 9; }
            if (!due) continue;
            if (st.state == S_AZAN) { st.snooze_until = now + 60; st.snooze_which = i; } else start_alarm(i, now);  // let an azan finish first
        }
        if (st.snooze_until && now >= st.snooze_until) { if (st.state == S_AZAN) st.snooze_until = now + 30; else start_alarm(st.snooze_which, now); }
        for (int k = 0; k < 3; k++) if (have[k]) for (int p = 0; p < 5; p++) if (S.p[p].on) {
            time_t at = days[k][six(p)];
            if (DUE(at)) start_azan(p, now);
            else if (S.p[p].pre && DUE(at - S.p[p].pre * 60) && (st.state == S_IDLE || st.state == S_TEST)) { begin(S_NOTICE, p, now); play(NULL, S.p[p].vol * 6 / 10 + 1, 0, 8); }
        }
    }
    // what's next
    st.next = -1; if (have[1]) { for (int i = 0; i < P_COUNT && st.next < 0; i++) if (days[1][i] > now) { st.next = i; st.next_at = days[1][i]; } if (st.next < 0 && have[2]) { st.next = P_FAJR; st.next_at = days[2][P_FAJR]; } }
    bool evening = have[1] && now >= days[1][P_MAGHRIB]; st.hijri = hijri_from_date(st.y, st.m, st.d, S.hijri_adj + evening);  // the Islamic day starts at sunset
    // dawn: the screen warms first, then one light strip, then both
    st.dawn = 0; if (now < dawn_off) dawn_light = false;
    if (S.dawn && have[1] && now >= dawn_off) {
        time_t f = days[1][P_FAJR]; int len = S.dawn_min * 60;
        if (now >= f - len && now < f + 900) { st.dawn = now >= f ? 1 : (float)(now - f + len) / (float)len; dawn_light = st.dawn >= 0.5f; } else dawn_light = false;
    } else dawn_light = false;
    int lamp = st.lamp_user; if (dawn_light) { int l = st.dawn >= 0.85f ? 2 : 1; if (l > lamp) lamp = l; }
    if ((st.state == S_AZAN && S.azan_light) || st.state == S_ALARM) lamp = 2;
    st.lamp = lamp;
    int mins = t.tm_hour * 60 + t.tm_min;
    if (S.night_auto && have[1]) st.night = now < days[1][P_FAJR] - (S.dawn ? S.dawn_min * 60 : 0) ? !(have[0] && now < days[0][P_ISHA] + 3600) : now >= days[1][P_ISHA] + 3600;
    else st.night = S.night_from <= S.night_to ? mins >= S.night_from && mins < S.night_to : mins >= S.night_from || mins < S.night_to;
    last = now; app_unlock();
}
