// PC stand-in for the board: files in a folder, curl for downloads, sound only counted (or written to a file)
#include "pc_plat.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
#include "app.h"
#include "plat.h"
int64_t pc_shift; int64_t pc_room = 8500000; int pc_audio_rate, pc_volume; long pc_audio_samples; bool pc_time_ok = true, pc_realtime = true, pc_ap; FILE *pc_wav; char pc_dir[160] = "/tmp/azclock";
time_t plat_now(void) { return time(NULL) + pc_shift; } bool plat_time_ok(void) { return pc_time_ok; } void plat_set_time(time_t t) { pc_shift = t - time(NULL); pc_time_ok = true; }
const char *plat_dir(bool sd) { return sd ? NULL : pc_dir; }
static int64_t used(void) { char c[260]; snprintf(c, sizeof c, "du -sb %s 2>/dev/null", pc_dir); FILE *p = popen(c, "r"); long long n = 0; if (p) { if (fscanf(p, "%lld", &n) != 1) n = 0; pclose(p); } return n; }
int64_t plat_total(bool sd) { (void)sd; return pc_room; } int64_t plat_free(bool sd) { (void)sd; int64_t f = pc_room - used(); return f > 0 ? f : 0; }
static void key_path(char *o, size_t n, const char *k) { snprintf(o, n, "%s/../azclock-%s.json", pc_dir, k); }
char *plat_load(const char *k) { char p[256]; key_path(p, sizeof p, k); FILE *f = fopen(p, "rb"); if (!f) return NULL; char *b = calloc(1, 65536); if (b && !fread(b, 1, 65535, f)) b[0] = 0; fclose(f); return b; }
void plat_save(const char *k, const char *v) { char p[256]; key_path(p, sizeof p, k); FILE *f = fopen(p, "wb"); if (f) { fputs(v, f); fclose(f); } }
typedef struct { void (*fn)(void *); void *arg; } th_t; static void *tramp(void *a) { th_t t = *(th_t *)a; free(a); t.fn(t.arg); return NULL; }
void plat_thread(void (*fn)(void *), void *arg, const char *name, int stack, int prio) { (void)name; (void)stack; (void)prio; th_t *t = malloc(sizeof *t); t->fn = fn; t->arg = arg; pthread_t p; pthread_create(&p, NULL, tramp, t); pthread_detach(p); }
int64_t plat_up_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
void plat_random(void *b, size_t n) { if (getrandom(b, n, 0) != (ssize_t)n) abort(); }
static FILE *fl; bool plat_flash_begin(size_t n) { (void)n; fl = fopen("/tmp/azclock-flash.bin", "wb"); return fl != NULL; } bool plat_flash_write(const void *d, size_t n) { return fwrite(d, 1, n, fl) == n; } bool plat_flash_end(bool keep) { fclose(fl); if (!keep) remove("/tmp/azclock-flash.bin"); return true; } void plat_forget(void) { static const char *const N[] = { "settings", "phones", "id", "updtry" }; for (int i = 0; i < 4; i++) { char p[256]; key_path(p, sizeof p, N[i]); remove(p); } }
void plat_restart(void) { fprintf(stderr, "restart\n"); exit(0); }
void plat_sleep_ms(int ms) { usleep(ms * 1000); } void *plat_big_alloc(size_t n) { return malloc(n); } void *plat_fast_alloc(size_t n) { return malloc(n); }
bool plat_audio_open(int rate) { pc_audio_rate = rate; pc_audio_samples = 0; return true; } void plat_audio_close(void) {} void plat_audio_volume(int v) { pc_volume = v; }
void plat_audio_write(const int16_t *x, int n) { if (pc_wav) fwrite(x, 2, n, pc_wav); pc_audio_samples += n; if (pc_realtime) usleep((useconds_t)(n * 1000000LL / pc_audio_rate)); }
bool plat_download(const char *url, plat_sink_t sink, void *ctx, char *err, size_t n) {
    char c[600]; if (strpbrk(url, "'\"\\`$")) { snprintf(err, n, "That link isn't valid."); return false; }
    long long total = 0; snprintf(c, sizeof c, "curl -sfIL --max-time 20 '%s' | tr -d '\\r' | awk 'tolower($1)==\"content-length:\"{n=$2}END{print n+0}'", url); FILE *p = popen(c, "r"); if (p) { if (fscanf(p, "%lld", &total) != 1) total = 0; pclose(p); }
    snprintf(c, sizeof c, "curl -sfL --max-time 120 '%s'", url); p = popen(c, "r"); if (!p) return false;
    char *b = malloc(8192); int k; bool ok = true; while (ok && (k = (int)fread(b, 1, 8192, p)) > 0) ok = sink(ctx, b, k, total ? total : -1);
    free(b); int rc = pclose(p); if (ok && rc) { snprintf(err, n, "The website didn't send that file. Check the link."); ok = false; } return ok;
}
char *plat_wifi_json(void) { return strdup(pc_ap ? "{\"mode\":\"ap\",\"ssid\":\"Azan-Clock-7F3A\",\"ip\":\"192.168.4.1\",\"rssi\":0,\"host\":\"azan-clock.local\"}" : "{\"mode\":\"sta\",\"ssid\":\"Home\",\"ip\":\"192.168.1.42\",\"rssi\":-52,\"host\":\"azan-clock.local\"}"); }
char *plat_wifi_scan(void) { return strdup("[{\"ssid\":\"Home\",\"rssi\":-50,\"lock\":true},{\"ssid\":\"Neighbor <5G>\",\"rssi\":-71,\"lock\":true},{\"ssid\":\"Cafe\",\"rssi\":-80,\"lock\":false}]"); }
void plat_wifi_join(const char *s, const char *p) { fprintf(stderr, "join %s (%zu characters)\n", s, strlen(p)); pc_ap = false; }
void plat_wifi_get(plat_wifi_t *w) { memset(w, 0, sizeof *w); w->mode = pc_ap ? 3 : 2; strcpy(w->ssid, pc_ap ? "Azan-Clock-7F3A" : "Home"); strcpy(w->ip, pc_ap ? "192.168.4.1" : "192.168.1.42"); strcpy(w->host, "azan-clock.local"); strcpy(w->pass, "kx7m2pqd"); w->rssi = -52; }
void plat_hotspot(void) { pc_ap = true; }
bool plat_unzip(void *d, size_t n, const void *s, size_t sn) { uLongf k = n; return uncompress(d, &k, s, sn) == Z_OK && k == n; }
