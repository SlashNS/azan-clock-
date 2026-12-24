// What the board (or the PC test) provides to the shared code
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#ifdef __cplusplus
extern "C" {
#endif
time_t plat_now(void);
bool plat_time_ok(void);
void plat_set_time(time_t t);                                   // also sets the backup clock chip
const char *plat_dir(bool sd);                                  // folder for recordings, NULL if there is no card
int64_t plat_free(bool sd); int64_t plat_total(bool sd);
char *plat_load(const char *key);                               // caller frees
void plat_save(const char *key, const char *value);
void plat_thread(void (*fn)(void *), void *arg, const char *name, int stack, int prio);
void plat_sleep_ms(int ms);
int64_t plat_up_ms(void);                                       // time since start, never jumps
void plat_random(void *out, size_t n);
bool plat_flash_begin(size_t n); bool plat_flash_write(const void *data, size_t n); bool plat_flash_end(bool keep);  // the spare copy of the software
void plat_restart(void);
void plat_forget(void);                                         // erases settings, phones and Wi-Fi, keeps recordings
bool plat_audio_open(int rate); void plat_audio_write(const int16_t *mono, int n); void plat_audio_close(void);
void plat_audio_volume(int percent);
typedef bool (*plat_sink_t)(void *ctx, const void *data, int n, int64_t total);
bool plat_download(const char *url, plat_sink_t sink, void *ctx, char *err, size_t n);
typedef struct { int mode; char ssid[33], ip[16], host[48], pass[16]; int rssi; } plat_wifi_t;  // mode 0 off, 1 connecting, 2 connected, 3 own hotspot
void plat_wifi_get(plat_wifi_t *w);
void plat_hotspot(void);                                       // open the clock's own hotspot for setup
char *plat_wifi_json(void);                                     // {"mode","ssid","ip","rssi","host"}, caller frees
char *plat_wifi_scan(void);                                     // [{"ssid","rssi","lock"}], caller frees
void plat_wifi_join(const char *ssid, const char *pass);
void *plat_fast_alloc(size_t n);                                // memory for the MP3 decoder; free() both
bool plat_unzip(void *dst, size_t n, const void *src, size_t sn);   // zlib data of known size
void *plat_big_alloc(size_t n);                                 // memory for large, slow buffers
#ifdef __cplusplus
}
#endif
