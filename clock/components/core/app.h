// The clock's brain: settings, azan library, schedule and web API. Plain C with no hardware in it,
// so the same code runs on the clock and in the tests on a PC. plat.h lists what each must provide.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "prayer.h"
#ifdef __cplusplus
extern "C" {
#endif

#define CLOCK_VERSION "1.1.0"
#define ALARMS 4
#define FILE_LEN 72
#define TITLE_LEN 80
#define LIB_MAX 40

// ---- settings ----
typedef struct { bool on; char azan[FILE_LEN]; int vol, pre; } prayer_set_t;   // azan "" = choose for me, pre = minutes of notice
enum { ALARM_CLOCK, ALARM_BEFORE_FAJR };
typedef struct { bool on, ramadan; int mode, hh, mm, before, days, vol; char sound[FILE_LEN], label[40]; } alarm_set_t; // days: bit 0 = Sunday
typedef struct {
    bool located; char city[64], country[4], tz[64], tzname[48]; double lat, lon;
    char method[16]; bool hanafi; int high_lat; double fajr_angle, isha_angle; int isha_min, adj[P_COUNT], hijri_adj;
    prayer_set_t p[5]; bool fade, level, dawn, azan_light; int dawn_min;
    alarm_set_t alarm[ALARMS]; int snooze;
    bool h24, night_auto; int bright_day, bright_night, night_from, night_to;
    char host[32];
} settings_t;
void settings_defaults(settings_t *s);
char *settings_to_json(const settings_t *s);                          // caller frees
bool settings_from_json(settings_t *s, const char *json);             // merges what it finds, clamps every value

// ---- azan library ----
typedef struct { char file[FILE_LEN], title[TITLE_LEN]; bool fajr, sd; float gain; int secs, size; } azan_t;
typedef struct { const char *title, *url; int secs, size; bool fajr; } catalog_t;
typedef struct { bool busy, ok; int pct, done; char title[TITLE_LEN], msg[96]; } job_t;  // done counts finished jobs
extern const catalog_t CATALOG[]; extern const int CATALOG_COUNT;
void lib_init(void);
int lib_count(void);
bool lib_get(int i, azan_t *out);
bool lib_find(const char *file, azan_t *out);
bool lib_path(const azan_t *a, char *out, size_t n);
bool lib_has_title(const char *title);
bool lib_download(const char *url, const char *title, bool fajr, char *err, size_t n);  // runs in the background
bool lib_upload_begin(char *tmp, size_t n, int64_t size, char *err, size_t en);         // gives a temporary file to fill
bool lib_upload_end(const char *tmp, const char *title, bool fajr, bool ok);            // checks and adds it in the background
bool lib_delete(const char *file);
bool lib_edit(const char *file, const char *title, int fajr);
job_t lib_job(void);
bool azan_for(int prayer /* 0..4 */, azan_t *out);                     // the recording this prayer will use, false = built-in chime

// ---- mp3 ----
typedef struct { int rate, secs; float lufs, peak; } mp3_info_t;
bool mp3_analyse(const char *path, mp3_info_t *out, void (*progress)(float));
float mp3_gain(const mp3_info_t *i);                                   // dB to bring recordings to one loudness

// ---- player ----
void player_init(void);
void player_play(const char *path /* NULL = chime */, float gain_db, int volume, int fade_s, int repeat_s);
void player_stop(void);
bool player_busy(void);
float player_pos(void);                                                // 0..1
void player_set_volume(int volume);

// ---- schedule ----
enum { S_IDLE, S_AZAN, S_ALARM, S_NOTICE, S_TEST };
typedef struct {
    int state, which;                 // prayer 0..4 or alarm 0..3
    char title[TITLE_LEN];            // recording that is playing
    time_t since, snooze_until; int snooze_which;
    bool have_times; int y, m, d; time_t t[P_COUNT], next_fajr;       // today
    int next; time_t next_at;         // next of the six, P_* and when (can be tomorrow's Fajr)
    hijri_t hijri; int lamp, lamp_user; float dawn;                    // lamp 0..2, dawn 0..1
    bool night;
} status_t;
extern settings_t S;                  // hold app_lock() while you use it
void app_lock(void); void app_unlock(void);
void app_init(void);
void app_tick(time_t now);            // call about once a second
status_t app_status(void);
void app_settings_changed(bool save);
void app_stop_button(bool long_press);// golden tip or a tap on the screen
void app_test(const char *file, int volume);
void app_lamp_toggle(void);
const char *app_prayer_name(int p6);  // 0..5

// ---- paired phones, the rest is in secure.h ----
#define PHONES 8
typedef struct { char id[9], name[40]; } phone_t;
bool pair_show(char code[7]);                                          // call while the code is on the screen; false = resting after too many tries
int pair_list(phone_t out[PHONES]);
bool pair_remove(const char *id);
const char *clock_id(void);                                            // tells one clock from another
void app_reset(void);                                                  // forgets phones, Wi-Fi and settings, then restarts

// ---- software updates: the app finds and sends them, the clock checks them ----
#define UPDATE_HEAD 112  // "AZANUPD1", size, version, SHA-256 of the program, signature over all of that
typedef struct { bool busy, ok; int pct; char msg[112]; } update_t;
typedef struct { uint8_t head[UPDATE_HEAD]; size_t got, size; void *sha; bool open; char ver[16]; const char *bad; } update_in_t;
void update_init(void);
update_t update_status(void);
bool update_take_begin(update_in_t *u, char *err, size_t n);           // false = not now, err says why
bool update_take(update_in_t *u, const void *data, size_t n);
bool update_take_end(update_in_t *u, bool complete);                   // true = checked and ready; the clock restarts by itself

// ---- web API ----
char *api_handle(const char *method, const char *path, const char *body, int *status); // what anyone on the network may call; the rest is sealed. Caller frees
bool query_get(const char *query, const char *key, char *out, size_t n);
#ifdef __cplusplus
}
#endif
