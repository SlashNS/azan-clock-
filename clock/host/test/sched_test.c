// Runs the clock's schedule second by second through months of made-up time
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "plat.h"
static time_t clk; static int plays, chimes; static bool busy; static time_t busy_until; static char last_path[200]; static int last_vol;
time_t plat_now(void) { return clk; } bool plat_time_ok(void) { return true; } void plat_set_time(time_t t) { clk = t; }
const char *plat_dir(bool sd) { return sd ? NULL : "/tmp/az"; } char *plat_load(const char *k) { (void)k; return NULL; } void plat_save(const char *k, const char *v) { (void)k; (void)v; }
void secure_init(void) {} void update_init(void) {} void plat_forget(void) {} void plat_restart(void) {} void lib_init(void) {} void player_init(void) {}
static azan_t A[2] = { { "makkah.mp3", "Makkah", false, false, -2, 200, 1 }, { "fajr.mp3", "Fajr", true, false, 4, 250, 1 } }; static int nlib = 2;
bool lib_find(const char *f, azan_t *o) { for (int i = 0; i < nlib; i++) if (!strcmp(A[i].file, f)) { if (o) *o = A[i]; return true; } return false; }
bool lib_path(const azan_t *a, char *o, size_t n) { snprintf(o, n, "/tmp/az/%s", a->file); return true; }
bool azan_for(int p, azan_t *o) { if (!nlib) return false; *o = A[p == 0]; return true; }
void player_play(const char *p, float g, int v, int f, int r) { (void)g; (void)f; plays++; if (!p) chimes++; snprintf(last_path, 200, "%s", p ? p : ""); last_vol = v; busy = true; busy_until = clk + (r ? r : 200); }
void player_stop(void) { busy = false; } bool player_busy(void) { return busy && clk < busy_until; } float player_pos(void) { return 0; } void player_set_volume(int v) { (void)v; }
static const char *hm(time_t t) { static char b[4][24]; static int k; struct tm x; localtime_r(&t, &x); strftime(b[k &= 3], 24, "%a %m-%d %H:%M:%S", &x); return b[k++]; }
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s at %s\n", __LINE__, #c, hm(clk)); exit(1); } } while (0)
static time_t at(int y, int m, int d, int H, int M) { struct tm t = { .tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_hour = H, .tm_min = M, .tm_isdst = -1 }; return mktime(&t); }
static void run_to(time_t t) { while (clk < t) { clk++; app_tick(clk); } }
int main(void) {
    app_init(); const char *J = "{\"located\":true,\"city\":\"San Jose\",\"lat\":37.3382,\"lon\":-121.8863,\"tz\":\"PST8PDT,M3.2.0,M11.1.0\",\"method\":\"isna\"}"; CHECK(settings_from_json(&S, J)); app_settings_changed(true);
    // 1. a whole year: five azans each day, at the minute the tables give, also across both clock changes
    clk = at(2026, 12, 23, 0, 0); time_t end = at(2027, 12, 23, 0, 0); int n = 0, prev = 0, days = 0; long secs = 0; int today = -1, count = 0;
    while (clk < end) {
        clk++; secs++; app_tick(clk); status_t s = app_status(); struct tm t; localtime_r(&clk, &t);
        if (t.tm_yday != today) { if (today >= 0) { CHECK(count == 5); days++; } today = t.tm_yday; count = 0; }
        if (s.state == S_AZAN && s.since == clk) { n++; count++; int p = s.which ? s.which + 1 : 0; CHECK(clk == s.t[p]); CHECK(clk % 60 == 0); CHECK(strcmp(last_path, s.which ? "/tmp/az/makkah.mp3" : "/tmp/az/fajr.mp3") == 0); CHECK(last_vol == (s.which ? 70 : 60)); }
        (void)prev;
    }
    printf("1. %d days, %d azans, all on time (%ld seconds simulated)\n", days, n, secs);
    // 2. alarms, snooze, weekdays, clock change
    settings_from_json(&S, "{\"alarms\":[{\"on\":true,\"hh\":7,\"mm\":15,\"days\":62,\"sound\":\"\",\"label\":\"Work\"}],\"prayers\":[{\"on\":false},{\"on\":false},{\"on\":false},{\"on\":false},{\"on\":false}],\"dawn\":false}"); app_settings_changed(false);
    int rings = 0; clk = at(2027, 3, 8, 0, 0); end = at(2027, 3, 22, 0, 0); while (clk < end) { clk++; app_tick(clk); status_t s = app_status(); if (s.state == S_ALARM && s.since == clk) { struct tm t; localtime_r(&clk, &t); rings++; CHECK(t.tm_hour == 7 && t.tm_min == 15 && t.tm_wday >= 1 && t.tm_wday <= 5); app_stop_button(true); } } CHECK(rings == 10);
    clk = at(2027, 3, 22, 7, 14); run_to(at(2027, 3, 22, 7, 15) + 5); CHECK(app_status().state == S_ALARM); app_stop_button(false); CHECK(app_status().state == S_IDLE && app_status().snooze_until == clk + 540);
    run_to(clk + 539); CHECK(app_status().state == S_IDLE); run_to(clk + 2); CHECK(app_status().state == S_ALARM); run_to(clk + 605); CHECK(app_status().state == S_IDLE); app_stop_button(true); printf("2. weekday alarm rang 10 times in 2 weeks across the clock change; snooze and time limit work\n");
    // 3. an alarm that falls inside an azan waits for it
    settings_from_json(&S, "{\"prayers\":[{\"on\":true},{\"on\":true},{\"on\":true},{\"on\":true},{\"on\":true}],\"alarms\":[{\"on\":false}]}"); app_settings_changed(false); clk = at(2027, 6, 1, 0, 0); app_tick(clk); status_t s = app_status(); time_t dh = s.t[P_DHUHR]; struct tm q; localtime_r(&dh, &q);
    char b[200]; snprintf(b, sizeof b, "{\"alarms\":[{\"on\":true,\"hh\":%d,\"mm\":%d,\"days\":127}]}", q.tm_min == 59 ? q.tm_hour + 1 : q.tm_hour, (q.tm_min + 1) % 60); settings_from_json(&S, b); app_settings_changed(false);
    clk = dh - 5; run_to(dh + 70); CHECK(app_status().state == S_AZAN); run_to(dh + 240); CHECK(app_status().state == S_ALARM); app_stop_button(true); printf("3. an alarm during the azan waited until it ended\n");
    // 4. suhoor alarm only in Ramadan 1448 (starts 8 Feb 2027 by Umm al-Qura)
    settings_from_json(&S, "{\"alarms\":[{\"on\":false},{\"on\":false},{\"on\":false},{\"on\":true,\"mode\":1,\"before\":45,\"ramadan\":true}]}"); app_settings_changed(false); int r = 0; time_t first = 0, lastr = 0;
    clk = at(2027, 1, 20, 0, 0); end = at(2027, 4, 1, 0, 0); while (clk < end) { clk++; app_tick(clk); s = app_status(); if (s.state == S_ALARM && s.since == clk) { r++; if (!first) first = clk; lastr = clk; CHECK(s.t[P_FAJR] - clk == 45 * 60); app_stop_button(true); } }
    printf("4. suhoor alarm rang on %d mornings, %s to %s\n", r, hm(first), hm(lastr)); CHECK(r == 29 || r == 30);
    // 5. dawn light, lamp, night, stop button, notice, time jump
    settings_from_json(&S, "{\"dawn\":true,\"dawnMin\":20,\"prayers\":[{\"on\":true,\"pre\":0},{\"on\":true,\"pre\":10}]}"); app_settings_changed(false); clk = at(2027, 5, 5, 3, 0); app_tick(clk); s = app_status(); time_t f = s.t[P_FAJR]; CHECK(s.night);
    run_to(f - 1201); CHECK(app_status().dawn == 0); run_to(f - 900); CHECK(app_status().dawn > 0.2 && app_status().lamp == 0 && !app_status().night); run_to(f - 500); CHECK(app_status().lamp == 1); run_to(f - 100); CHECK(app_status().lamp == 2); run_to(f + 3); CHECK(app_status().state == S_AZAN); app_stop_button(false); CHECK(app_status().state == S_IDLE); run_to(clk + 2); CHECK(app_status().lamp == 2); app_stop_button(false); run_to(clk + 2); CHECK(app_status().lamp == 0); run_to(f + 1000); CHECK(app_status().lamp == 0);
    app_stop_button(false); run_to(clk + 1); CHECK(app_status().lamp == 1); app_stop_button(false); app_stop_button(false); run_to(clk + 1); CHECK(app_status().lamp == 0);
    dh = app_status().t[P_DHUHR]; run_to(dh - 600); CHECK(app_status().state == S_NOTICE && app_status().which == 1); run_to(dh - 580); CHECK(app_status().state == S_IDLE);
    int before = plays; clk = dh + 3600; app_tick(clk); CHECK(plays == before); clk = dh - 30; app_tick(clk); run_to(dh); CHECK(app_status().state == S_AZAN); printf("5. dawn light, lamp button, notice and clock corrections behave\n");
    // 6. no recordings at all: the chime plays
    nlib = 0; int c0 = chimes; run_to(app_status().t[P_ASR] + 1); CHECK(chimes == c0 + 1 && app_status().state == S_AZAN); printf("6. with an empty library the chime plays\n");
    // 7. settings survive nonsense
    settings_t old = S; CHECK(!settings_from_json(&S, "nonsense")); settings_from_json(&S, "{\"lat\":999,\"snooze\":-5,\"method\":\"zzz\",\"tz\":\"$(reboot)\",\"host\":\"a b\",\"prayers\":[{\"azan\":\"../../etc/passwd\",\"vol\":1e9}],\"alarms\":[{\"hh\":99,\"label\":\"\\u0633\\u062d\\u0648\\u0631\"}],\"brightDay\":\"x\"}");
    CHECK(S.lat == 90 && S.snooze == 1 && !strcmp(S.method, old.method) && !strcmp(S.tz, old.tz) && !strcmp(S.host, old.host) && !S.p[0].azan[0] && S.p[0].vol == 100 && S.alarm[0].hh == 23 && S.bright_day == old.bright_day);
    char *j = settings_to_json(&S); settings_t z; settings_defaults(&z); settings_from_json(&z, j); char *j2 = settings_to_json(&z); CHECK(!strcmp(j, j2)); free(j); free(j2); printf("7. bad settings are refused or clamped, and saving then loading gives the same settings\nALL PASSED\n");
}
