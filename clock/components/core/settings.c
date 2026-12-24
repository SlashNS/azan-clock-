#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "cJSON.h"

enum { F_BOOL, F_INT, F_DBL, F_STR, F_FILE, F_TZ, F_HOST };
typedef struct { const char *key; uint8_t type; uint16_t off, len; double lo, hi; } field_t;
#define B(k, m) { k, F_BOOL, offsetof(T, m), 0, 0, 1 }
#define I(k, m, a, b) { k, F_INT, offsetof(T, m), 0, a, b }
#define D(k, m, a, b) { k, F_DBL, offsetof(T, m), 0, a, b }
#define ST(k, m, t) { k, t, offsetof(T, m), sizeof(((T *)0)->m), 0, 0 }
#define N(a) (int)(sizeof(a) / sizeof *(a))
#define T settings_t
static const field_t MAIN[] = {
    B("located", located), ST("city", city, F_STR), ST("country", country, F_STR), ST("tz", tz, F_TZ), ST("tzname", tzname, F_STR), D("lat", lat, -90, 90), D("lon", lon, -180, 180),
    ST("method", method, F_STR), B("hanafi", hanafi), I("highLat", high_lat, 0, 2), D("fajrAngle", fajr_angle, 5, 25), D("ishaAngle", isha_angle, 5, 25), I("ishaMin", isha_min, 0, 180), I("hijriAdj", hijri_adj, -3, 3),
    B("fade", fade), B("level", level), B("dawn", dawn), I("dawnMin", dawn_min, 5, 60), B("azanLight", azan_light), I("snooze", snooze, 1, 60),
    B("h24", h24), B("nightAuto", night_auto), I("brightDay", bright_day, 5, 100), I("brightNight", bright_night, 0, 100), I("nightFrom", night_from, 0, 1439), I("nightTo", night_to, 0, 1439), ST("host", host, F_HOST),
};
#undef T
#define T prayer_set_t
static const field_t PRAY[] = { B("on", on), ST("azan", azan, F_FILE), I("vol", vol, 1, 100), I("pre", pre, 0, 60) };
#undef T
#define T alarm_set_t
static const field_t ALRM[] = { B("on", on), B("ramadan", ramadan), I("mode", mode, 0, 1), I("hh", hh, 0, 23), I("mm", mm, 0, 59), I("before", before, 0, 240), I("days", days, 0, 127), I("vol", vol, 1, 100), ST("sound", sound, F_FILE), ST("label", label, F_STR) };
#undef T

void settings_defaults(settings_t *s) {
    memset(s, 0, sizeof *s);
    strcpy(s->tz, "UTC0"); strcpy(s->tzname, "UTC"); strcpy(s->method, "mwl"); strcpy(s->host, "azan-clock");
    s->fajr_angle = 18; s->isha_angle = 17; s->fade = s->level = s->dawn = s->azan_light = s->night_auto = true;
    s->dawn_min = 20; s->snooze = 9; s->bright_day = 85; s->bright_night = 6; s->night_from = 22 * 60 + 30; s->night_to = 6 * 60;
    for (int i = 0; i < 5; i++) { s->p[i].on = true; s->p[i].vol = i == 0 ? 60 : 70; }
    for (int i = 0; i < ALARMS; i++) { s->alarm[i].hh = 7; s->alarm[i].days = 127; s->alarm[i].vol = 60; s->alarm[i].before = 45; }
    s->alarm[3].mode = ALARM_BEFORE_FAJR; s->alarm[3].ramadan = true; strcpy(s->alarm[3].label, "Suhoor");
}

static cJSON *write_fields(const void *base, const field_t *f, int n) {
    cJSON *o = cJSON_CreateObject();
    for (int i = 0; i < n; i++) {
        const char *p = (const char *)base + f[i].off;
        if (f[i].type == F_BOOL) cJSON_AddBoolToObject(o, f[i].key, *(const bool *)p);
        else if (f[i].type == F_INT) cJSON_AddNumberToObject(o, f[i].key, *(const int *)p);
        else if (f[i].type == F_DBL) cJSON_AddNumberToObject(o, f[i].key, *(const double *)p);
        else cJSON_AddStringToObject(o, f[i].key, p);
    }
    return o;
}
char *settings_to_json(const settings_t *s) {
    cJSON *o = write_fields(s, MAIN, N(MAIN)); cJSON_AddItemToObject(o, "adj", cJSON_CreateIntArray(s->adj, P_COUNT));
    cJSON *p = cJSON_AddArrayToObject(o, "prayers"), *a = cJSON_AddArrayToObject(o, "alarms");
    for (int i = 0; i < 5; i++) cJSON_AddItemToArray(p, write_fields(&s->p[i], PRAY, N(PRAY)));
    for (int i = 0; i < ALARMS; i++) cJSON_AddItemToArray(a, write_fields(&s->alarm[i], ALRM, N(ALRM)));
    char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); return t;
}

// copies whole UTF-8 characters only, and drops control characters
static void copy_text(char *dst, const char *src, size_t n) {
    size_t o = 0;
    while (*src) {
        unsigned char c = (unsigned char)*src; size_t k = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        if (strnlen(src, k) < k || o + k >= n) break;
        if (c >= 0x20 && c != 0x7F) { memcpy(dst + o, src, k); o += k; }
        src += k;
    }
    dst[o] = 0;
}
static bool only(const char *s, const char *allowed) { return s[strspn(s, allowed)] == 0; }
#define ALNUM "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
static void read_fields(void *base, const field_t *f, int n, const cJSON *o) {
    for (int i = 0; i < n; i++) {
        const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, f[i].key); char *p = (char *)base + f[i].off; if (!v) continue;
        if (f[i].type == F_BOOL) { if (cJSON_IsBool(v)) *(bool *)p = cJSON_IsTrue(v); }
        else if (f[i].type <= F_DBL) {
            if (!cJSON_IsNumber(v) || !isfinite(v->valuedouble)) continue;
            double x = v->valuedouble; if (x < f[i].lo) x = f[i].lo; if (x > f[i].hi) x = f[i].hi;
            if (f[i].type == F_INT) *(int *)p = (int)lround(x); else *(double *)p = x;
        } else if (cJSON_IsString(v)) {
            const char *s = v->valuestring;
            if (f[i].type == F_TZ && (!*s || strlen(s) >= f[i].len || !only(s, ALNUM "<>+-,./:"))) continue;
            if (f[i].type == F_FILE && (strlen(s) >= f[i].len || !only(s, ALNUM "._-"))) continue;
            if (f[i].type == F_HOST && (!*s || strlen(s) >= f[i].len || !only(s, ALNUM "-") || *s == '-')) continue;
            copy_text(p, s, f[i].len);
        }
    }
}
bool settings_from_json(settings_t *s, const char *json) {
    cJSON *o = cJSON_Parse(json); if (!cJSON_IsObject(o)) { cJSON_Delete(o); return false; }
    char old[sizeof s->method]; strcpy(old, s->method);
    read_fields(s, MAIN, N(MAIN), o); if (prayer_method_find(s->method) < 0) strcpy(s->method, old);
    const cJSON *a = cJSON_GetObjectItem(o, "adj"), *v; int i = 0;
    cJSON_ArrayForEach(v, a) if (i < P_COUNT) { if (cJSON_IsNumber(v)) s->adj[i] = v->valueint < -60 ? -60 : v->valueint > 60 ? 60 : v->valueint; i++; }
    i = 0; a = cJSON_GetObjectItem(o, "prayers"); cJSON_ArrayForEach(v, a) if (i < 5) { if (cJSON_IsObject(v)) read_fields(&s->p[i], PRAY, N(PRAY), v); i++; }
    i = 0; a = cJSON_GetObjectItem(o, "alarms"); cJSON_ArrayForEach(v, a) if (i < ALARMS) { if (cJSON_IsObject(v)) read_fields(&s->alarm[i], ALRM, N(ALRM), v); i++; }
    cJSON_Delete(o); return true;
}
