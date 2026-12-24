// Tests of the clock's own code, run on a PC. Each line that fails says what was expected.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app.h"
#include "cJSON.h"
#include "mbedtls/base64.h"
#include "mbedtls/gcm.h"
#include "pc_plat.h"
#include "plat.h"
#include "secure.h"
static int bad, all; static const char *group = "";
#define OK(x) do { all++; if (!(x)) { bad++; printf("FAILED %s, line %d: %s\n", group, __LINE__, #x); } } while (0)
static void hx(const char *s, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); o[i] = (uint8_t)v; } }
static time_t at(int y, int m, int d, int H, int M, int s) { struct tm t = { .tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_hour = H, .tm_min = M, .tm_sec = s, .tm_isdst = -1 }; return mktime(&t); }
static uint32_t rnd = 12345; static uint32_t r32(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; return rnd ^= rnd << 5; }

static void t_prayer(void) {
    group = "prayer times"; prayer_config_t c = { .lat = 37.339, .lon = -121.895, .method = prayer_method_find("isna") }; time_t t[P_COUNT];
    static const long WANT[] = { 1798034460, 1798039140, 1798056480, 1798065420, 1798073700, 1798078380 };  // San Jose, checked against the "adhan" library
    OK(prayer_times(&c, 2026, 12, 23, t)); for (int i = 0; i < P_COUNT; i++) OK(labs((long)t[i] - WANT[i]) <= 60);
    OK(prayer_method_find("nonsense") < 0);
    for (int m = 0; m < PRAYER_METHOD_COUNT; m++) for (int la = -60; la <= 60; la += 15) for (int mo = 1; mo <= 12; mo++) {  // always in order, everywhere people live
        c.method = m; c.lat = la; c.high_lat = abs(la) > 48 ? HL_SEVENTH : 0; c.lon = la * 2; c.hanafi = mo & 1; c.fajr_angle = 18; c.isha_angle = 17; if (!prayer_times(&c, 2027, mo, 15, t)) { OK(!"no times"); continue; } bool up = true; for (int i = 1; i < P_COUNT; i++) up = up && t[i] > t[i - 1]; OK(up); OK(t[5] - t[0] < 86400);
    }
    hijri_t h = hijri_from_date(2026, 2, 18, 0); OK(h.year == 1447 && h.month == 9 && h.day == 1);  // first of Ramadan 1447, Umm al-Qura
    h = hijri_from_date(2026, 3, 20, 0); OK(h.year == 1447 && h.month == 10 && h.day == 1);
    OK(fabs(qibla_bearing(40.7128, -74.0060) - 58.48) < 0.1); OK(fabs(qibla_bearing(-6.2, 106.8) - 295.15) < 0.2);
}
static void t_settings(void) {
    group = "settings"; settings_t s; settings_defaults(&s);
    OK(settings_from_json(&s, "{\"lat\":999,\"snooze\":-5,\"brightDay\":0,\"method\":\"bogus\",\"tz\":\"X$(reboot)\",\"city\":\"Me\\u0001dina\",\"adj\":[500,\"x\",-500],\"prayers\":[{\"vol\":900}],\"alarms\":[{\"hh\":77,\"mm\":-1,\"sound\":\"../../etc/passwd\"}]}"));
    OK(s.lat == 90); OK(s.snooze == 1); OK(s.bright_day == 5); OK(!strcmp(s.method, "mwl")); OK(!strcmp(s.tz, "UTC0")); OK(!strcmp(s.city, "Medina")); OK(s.adj[0] == 60 && s.adj[1] == 0 && s.adj[2] == -60); OK(s.p[0].vol == 100); OK(s.alarm[0].hh == 23 && s.alarm[0].mm == 0 && !*s.alarm[0].sound);
    OK(!settings_from_json(&s, "[]")); OK(!settings_from_json(&s, "{")); OK(!settings_from_json(&s, ""));
    char *j = settings_to_json(&s); settings_t u; settings_defaults(&u); OK(settings_from_json(&u, j)); char *k = settings_to_json(&u); OK(!strcmp(j, k));
    for (int i = 0; i < 60000; i++) { char *f = strdup(j); size_t n = strlen(f); for (int e = r32() % 6; e >= 0; e--) f[r32() % n] = (char)(r32() % 255 + 1); if (r32() % 4 == 0) f[r32() % n] = 0; settings_from_json(&u, f); free(f); if (u.snooze < 1 || u.snooze > 60 || u.lat > 90 || u.alarm[0].hh > 23 || strlen(u.city) > 63) { OK(!"broken text got through"); break; } }
    free(j); free(k); all++;
}
static void step(time_t from, time_t to) { for (time_t t = from; t <= to; t++) { pc_shift = t - time(NULL); app_tick(t); } }
static void t_schedule(void) {
    group = "schedule"; settings_defaults(&S); settings_from_json(&S, "{\"located\":true,\"lat\":37.339,\"lon\":-121.895,\"tz\":\"PST8PDT,M3.2.0,M11.1.0\",\"method\":\"isna\",\"alarms\":[{\"on\":true,\"hh\":14,\"mm\":30,\"days\":127}]}"); app_settings_changed(false);
    time_t noon = at(2026, 12, 23, 11, 0, 0); step(noon, noon + 2); status_t s = app_status(); OK(s.have_times && s.next == P_DHUHR && s.state == S_IDLE); time_t dh = s.next_at;
    step(dh - 2, dh - 1); OK(app_status().state == S_IDLE); step(dh, dh); s = app_status(); OK(s.state == S_AZAN && s.which == 1 && s.lamp == 2); app_stop_button(false); OK(app_status().state == S_IDLE); step(dh + 1, dh + 5); OK(app_status().state == S_IDLE);
    time_t al = at(2026, 12, 23, 14, 30, 0); step(al - 2, al); OK(app_status().state == S_ALARM); app_stop_button(false); s = app_status(); OK(s.state == S_IDLE && s.snooze_until == al + 9 * 60); step(s.snooze_until - 1, s.snooze_until); OK(app_status().state == S_ALARM); app_stop_button(true); OK(app_status().snooze_until == 0 && app_status().state == S_IDLE);
    time_t asr = app_status().t[P_ASR]; step(asr - 5, asr - 5); step(asr + 3600, asr + 3601); OK(app_status().state == S_IDLE);  // a missed azan isn't played late
    S.p[3].on = false; time_t mg = app_status().t[P_MAGHRIB]; step(mg - 1, mg + 1); OK(app_status().state == S_IDLE); S.p[3].on = true;
    S.p[4].pre = 10; time_t is = app_status().t[P_ISHA]; step(is - 601, is - 600); OK(app_status().state == S_NOTICE); app_stop_button(true);
    time_t late = at(2026, 12, 23, 23, 59, 58); step(late, late + 4); s = app_status(); OK(s.d == 24 && s.next == P_FAJR);
    time_t fj = s.t[P_FAJR]; step(fj - 21 * 60, fj - 21 * 60 + 1); OK(app_status().dawn == 0); step(fj - 60, fj - 60); OK(app_status().dawn > 0.9f && app_status().lamp == 2);
}
static bool gcm(bool enc, const uint8_t *key, uint8_t dir, uint64_t n, const uint8_t *in, size_t len, uint8_t *out, uint8_t *tag) {
    uint8_t iv[12] = { dir }; for (int i = 0; i < 8; i++) iv[11 - i] = (uint8_t)(n >> 8 * i); mbedtls_gcm_context g; mbedtls_gcm_init(&g); mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256);
    int r = enc ? mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, len, iv, 12, (const uint8_t *)"AZ1", 3, in, out, 16, tag) : mbedtls_gcm_auth_decrypt(&g, len, iv, 12, (const uint8_t *)"AZ1", 3, tag, 16, in, out); mbedtls_gcm_free(&g); return !r;
}
static char *wrap(const uint8_t *sid, const uint8_t *key, uint64_t n, const char *m) { size_t l = strlen(m), o; uint8_t *b = malloc(l + 40); memcpy(b, sid, 16); for (int i = 0; i < 8; i++) b[23 - i] = (uint8_t)(n >> 8 * i); gcm(true, key, 1, n, (const uint8_t *)m, l, b + 24, b + 24 + l); char *t = malloc((l + 40) * 2); mbedtls_base64_encode((uint8_t *)t, (l + 40) * 2, &o, b, l + 40); t[o] = 0; free(b); return t; }
static int post(const char *path, const char *body, char **out) { int st; char *a = api_handle("POST", path, body, &st); if (out) *out = a; else free(a); return st; }
static void t_secure(void) {
    group = "private link"; uint8_t w[32], x[32], y[32], pa[65], pb[65], ke[16], ca[32], cb[32], v[32];
    // RFC 9382, appendix B, first P-256 example. There the server is A, so this checks B's side with A's half taken from the phone's code.
    hx("2ee57912099d31560b3a44b1184b9b4866e904c49d12ac5042c97dca461b1a5f", w, 32); hx("dcb60106f276b02606d8ef0a328c02e4b629f84f89786af5befb0bc75b6e66be", y, 32); (void)x;
    FILE *f = fopen("/tmp/azclock-vector", "r"); char h[140] = ""; if (f) { if (!fgets(h, sizeof h, f)) h[0] = 0; fclose(f); }
    if (strlen(h) >= 130) { hx(h, pa, 65); OK(spake2_b("server", "client", w, y, pa, pb, ke, ca, cb)); hx("0e0672dc86f8e45565d338b0540abe69", v, 16); OK(!memcmp(ke, v, 16)); hx("58ad4aa88e0b60d5061eb6b5dd93e80d9c4f00d127c65b3b35b1b5281fee38f0", v, 32); OK(!memcmp(ca, v, 32)); hx("d3e2e547f1ae04f2dbdbf0fc4b79f8ecff2dff314b5d32fe9fcef2fb26dc459b", v, 32); OK(!memcmp(cb, v, 32)); }
    else printf("skipped the RFC example (run the app's link test first)\n");
    memset(pa, 0, 65); OK(!spake2_b("a", "b", w, NULL, pa, pb, ke, ca, cb)); pa[0] = 4; pa[1] = 9; OK(!spake2_b("a", "b", w, NULL, pa, pb, ke, ca, cb));  // points that aren't on the curve
    char *a; OK(post("/api/pair", "{\"a\":\"00\"}", NULL) == 400); OK(post("/api/pair", "{\"c\":\"zz\"}", NULL) == 400); OK(post("/api/pair", "junk", NULL) == 404); OK(post("/api/open", "{\"id\":\"deadbeef\"}", NULL) == 401); OK(post("/api/settings", "{\"h24\":true}", NULL) == 404); OK(!S.h24); int st; free(api_handle("GET", "/api/settings", NULL, &st)); OK(st == 404);
    // a phone with a known key, as if it had paired
    plat_save("phones", "[{\"id\":\"0badf00d\",\"name\":\"Test\",\"key\":\"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f\"}]"); secure_init(); phone_t p[PHONES]; OK(pair_list(p) == 1 && !strcmp(p[0].name, "Test"));
    char sid[33]; OK(secure_open("0badf00d", sid)); OK(!secure_open("0badf00e", sid + 0) || !"unknown phone"); OK(secure_open("0badf00d", sid)); uint8_t s[16], key[32], base[32]; hx(sid, s, 16); for (int i = 0; i < 32; i++) base[i] = (uint8_t)i; clock_hmac(base, 32, "session", 7, s, 16, key);
    char *m = wrap(s, key, 1, "{\"p\":\"settings\",\"b\":{\"h24\":true}}"); OK(post("/api/s", m, &a) == 200); OK(S.h24); size_t n; uint8_t raw[400], plain[400] = { 0 }; if (a && *a == '"') { mbedtls_base64_decode(raw, 400, &n, (uint8_t *)a + 1, strlen(a) - 2); OK(gcm(false, key, 2, 1, raw, n - 16, plain, raw + n - 16)); OK(!strcmp((char *)plain, "{\"s\":200,\"b\":{\"ok\":true}}")); } free(a);
    OK(post("/api/s", m, NULL) == 409);  // the same message again
    char *m3 = wrap(s, key, 3, "{\"p\":\"phones\"}"), *m2 = wrap(s, key, 2, "{\"p\":\"phones\"}"); OK(post("/api/s", m3, NULL) == 200); OK(post("/api/s", m2, NULL) == 200); OK(post("/api/s", m2, NULL) == 409); OK(post("/api/s", m3, NULL) == 409);  // slightly out of order is fine, twice is not
    char *big = wrap(s, key, 1000, "{\"p\":\"phones\"}"), *old = wrap(s, key, 5, "{\"p\":\"phones\"}"), *zero = wrap(s, key, 0, "{\"p\":\"phones\"}"); OK(post("/api/s", big, NULL) == 200); OK(post("/api/s", old, NULL) == 409); OK(post("/api/s", zero, NULL) == 409);
    char *t = wrap(s, key, 2000, "{\"p\":\"phones\"}"); int through = 0; for (size_t i = 0; i < strlen(t); i++) { char c = t[i]; t[i] = c == 'A' ? 'B' : 'A'; if (post("/api/s", t, NULL) == 200) through++; t[i] = c; } OK(through == 0); OK(post("/api/s", t, NULL) == 200);  // any changed letter
    for (int i = 0; i < 20000; i++) { char f2[120]; int l = (int)(r32() % 119); for (int k = 0; k < l; k++) f2[k] = (char)(r32() % 255 + 1); f2[l] = 0; post("/api/s", f2, NULL); } all++;
    char tk[33]; ticket_make("/api/update", 500, tk); OK(!ticket_take(tk, "/api/update", 501)); OK(!ticket_take(tk, "/api/update", 500)); ticket_make("/api/update", 500, tk); OK(ticket_take(tk, "/api/update", 500)); OK(!ticket_take(tk, "/api/update", 500)); OK(!ticket_take("", "/api/update", 500)); OK(!ticket_take(NULL, "", 0));
    for (int i = 0; i < 40; i++) secure_open("0badf00d", sid);  // a flood of new sessions doesn't close the one in use
    char *still = wrap(s, key, 3000, "{\"p\":\"phones\"}"); OK(post("/api/s", still, NULL) == 200); OK(pair_remove("0badf00d")); free(still); still = wrap(s, key, 3001, "{\"p\":\"phones\"}"); OK(post("/api/s", still, NULL) == 409); OK(!secure_open("0badf00d", sid));
    char code[7]; OK(pair_show(code) && strlen(code) == 6); for (int i = 0; i < 5; i++) { char b[131], c[65]; OK(pair_start(h, b, c) == (strlen(h) >= 130 ? 200 : 400)); } if (strlen(h) >= 130) { char b[131], c[65] = "", id2[9]; h[130] = 0; OK(pair_start(h, b, c) == 429); OK(!pair_show(code)); OK(pair_finish(c, id2) != 200); }
    free(m); free(m2); free(m3); free(big); free(old); free(zero); free(t); free(still);
}
static void t_mp3(const char *path) {
    group = "recordings"; mp3_info_t i; if (path) { OK(mp3_analyse(path, &i, NULL)); OK(i.secs > 60 && i.rate >= 8000 && i.lufs < 0); }
    FILE *f = path ? fopen(path, "rb") : NULL; static uint8_t b[60000]; size_t n = f ? fread(b, 1, sizeof b, f) : sizeof b; if (f) fclose(f);
    for (int k = 0; k < 150; k++) { static uint8_t c[60000]; memcpy(c, b, n); for (int e = 0; e < 40; e++) c[r32() % n] = (uint8_t)r32(); f = fopen("/tmp/azunit.mp3", "wb"); fwrite(c, 1, r32() % n + 1, f); fclose(f); mp3_analyse("/tmp/azunit.mp3", &i, NULL); } all++;  // damaged files may be refused but never crash
    char tmp[200], err[128]; OK(!lib_upload_begin(tmp, sizeof tmp, 900000000, err, sizeof err)); OK(!lib_download("ftp://x/y.mp3", "x", false, err, sizeof err)); OK(!lib_delete("../azclock-settings.json"));
}
int main(int argc, char **argv) {
    strcpy(pc_dir, "/tmp/azunit/lib"); if (system("rm -rf /tmp/azunit; mkdir -p /tmp/azunit/lib")) return 1; pc_realtime = true; app_init();
    t_prayer(); t_settings(); t_schedule(); t_secure(); t_mp3(argc > 1 ? argv[1] : NULL); printf("%d checks, %d failed\n", all, bad); return bad != 0;
}
