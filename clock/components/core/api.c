// The JSON API behind the phone page
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "cJSON.h"
#include "plat.h"
#include "secure.h"

static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
bool query_get(const char *q, const char *key, char *out, size_t n) {
    size_t k = strlen(key); out[0] = 0;
    while (q && *q) {
        if (!strncmp(q, key, k) && q[k] == '=') {
            size_t o = 0; q += k + 1;
            while (*q && *q != '&' && o + 1 < n) { char c = *q; if (c == '+') c = ' '; else if (c == '%' && hexv(q[1]) >= 0 && hexv(q[2]) >= 0) { c = (char)(hexv(q[1]) * 16 + hexv(q[2])); q += 2; } if ((unsigned char)c >= 32) out[o++] = c; q++; }
            out[o] = 0; return true;
        }
        q = strchr(q, '&'); if (q) q++;
    }
    return false;
}
static char *done(cJSON *o) { char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); return t; }
static char *fail(int *status, int code, const char *msg) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "error", msg); *status = code; return done(o); }
static char *ok(void) { cJSON *o = cJSON_CreateObject(); cJSON_AddBoolToObject(o, "ok", true); return done(o); }
static void add_json(cJSON *o, const char *key, char *text) { cJSON *v = text ? cJSON_Parse(text) : NULL; free(text); cJSON_AddItemToObject(o, key, v ? v : cJSON_CreateNull()); }
static cJSON *times(const time_t t[P_COUNT]) { cJSON *a = cJSON_CreateArray(); for (int i = 0; i < P_COUNT; i++) cJSON_AddItemToArray(a, cJSON_CreateNumber((double)t[i])); return a; }

static char *state(void) {
    status_t s = app_status(); job_t j = lib_job(); time_t now = plat_now(); cJSON *o = cJSON_CreateObject(), *x; char d[16];
    cJSON_AddStringToObject(o, "version", CLOCK_VERSION); cJSON_AddNumberToObject(o, "now", (double)now); cJSON_AddBoolToObject(o, "timeOk", plat_time_ok());
    snprintf(d, sizeof d, "%04d-%02d-%02d", s.y, s.m, s.d); cJSON_AddStringToObject(o, "date", d);
    if (s.y) { x = cJSON_AddObjectToObject(o, "hijri"); cJSON_AddNumberToObject(x, "y", s.hijri.year); cJSON_AddNumberToObject(x, "m", s.hijri.month); cJSON_AddNumberToObject(x, "d", s.hijri.day); cJSON_AddStringToObject(x, "name", HIJRI_MONTHS[(s.hijri.month + 11) % 12]); }
    if (s.have_times) { cJSON_AddItemToObject(o, "times", times(s.t)); x = cJSON_AddObjectToObject(o, "next"); cJSON_AddNumberToObject(x, "i", s.next); cJSON_AddNumberToObject(x, "t", (double)s.next_at); }
    app_lock(); if (S.located) cJSON_AddNumberToObject(o, "qibla", (int)(qibla_bearing(S.lat, S.lon) * 10 + 0.5) / 10.0); app_unlock();
    static const char *const NAMES[] = { "idle", "azan", "alarm", "notice", "test" };
    x = cJSON_AddObjectToObject(o, "playing"); cJSON_AddStringToObject(x, "state", NAMES[s.state]); cJSON_AddNumberToObject(x, "which", s.which); cJSON_AddStringToObject(x, "title", s.state ? s.title : ""); cJSON_AddNumberToObject(x, "pos", s.state ? (int)(player_pos() * 1000) / 1000.0 : 0); cJSON_AddNumberToObject(x, "snoozeUntil", (double)s.snooze_until);
    x = cJSON_AddObjectToObject(o, "job"); cJSON_AddBoolToObject(x, "busy", j.busy); cJSON_AddBoolToObject(x, "ok", j.ok); cJSON_AddNumberToObject(x, "pct", j.pct); cJSON_AddNumberToObject(x, "done", j.done); cJSON_AddStringToObject(x, "title", j.title); cJSON_AddStringToObject(x, "msg", j.msg);
    x = cJSON_AddObjectToObject(o, "storage"); bool sd = plat_dir(true) != NULL; cJSON_AddBoolToObject(x, "sd", sd); cJSON_AddNumberToObject(x, "free", (double)plat_free(sd)); cJSON_AddNumberToObject(x, "total", (double)plat_total(sd));
    cJSON_AddNumberToObject(o, "lamp", s.lamp); update_t up = update_status(); x = cJSON_AddObjectToObject(o, "update"); cJSON_AddBoolToObject(x, "busy", up.busy); cJSON_AddBoolToObject(x, "ok", up.ok); cJSON_AddNumberToObject(x, "pct", up.pct); cJSON_AddStringToObject(x, "msg", up.msg);
    add_json(o, "wifi", plat_wifi_json()); return done(o);
}
static char *library(void) {
    cJSON *o = cJSON_CreateObject(), *a = cJSON_AddArrayToObject(o, "library"), *u = cJSON_AddArrayToObject(o, "used"); azan_t z;
    for (int i = 0; lib_get(i, &z); i++) { cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "file", z.file); cJSON_AddStringToObject(e, "title", z.title); cJSON_AddBoolToObject(e, "fajr", z.fajr); cJSON_AddBoolToObject(e, "sd", z.sd); cJSON_AddNumberToObject(e, "secs", z.secs); cJSON_AddNumberToObject(e, "size", z.size); cJSON_AddItemToArray(a, e); }
    for (int p = 0; p < 5; p++) cJSON_AddItemToArray(u, cJSON_CreateString(azan_for(p, &z) ? z.title : "Chime"));  // what each prayer will play
    a = cJSON_AddArrayToObject(o, "catalog");
    for (int i = 0; i < CATALOG_COUNT; i++) { cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "title", CATALOG[i].title); cJSON_AddStringToObject(e, "url", CATALOG[i].url); cJSON_AddNumberToObject(e, "secs", CATALOG[i].secs); cJSON_AddNumberToObject(e, "size", CATALOG[i].size); cJSON_AddBoolToObject(e, "fajr", CATALOG[i].fajr); cJSON_AddBoolToObject(e, "have", lib_has_title(CATALOG[i].title)); cJSON_AddItemToArray(a, e); }
    return done(o);
}
static char *methods(void) {
    cJSON *a = cJSON_CreateArray(); for (int i = 0; i < PRAYER_METHOD_COUNT; i++) { const prayer_method_t *m = &PRAYER_METHODS[i]; cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "id", m->id); cJSON_AddStringToObject(e, "name", m->name); cJSON_AddNumberToObject(e, "fajr", m->fajr); cJSON_AddNumberToObject(e, "isha", m->isha); cJSON_AddNumberToObject(e, "ishaMin", m->isha_min); cJSON_AddItemToArray(a, e); }
    return done(a);
}
static char *month(const char *q, int *status) {
    char b[8]; int y, m; status_t s = app_status(); y = query_get(q, "y", b, sizeof b) ? atoi(b) : s.y; m = query_get(q, "m", b, sizeof b) ? atoi(b) : s.m; if (y < 2000 || y > 2099 || m < 1 || m > 12) return fail(status, 400, "That month isn't available.");
    app_lock(); prayer_config_t c = { .lat = S.lat, .lon = S.lon, .method = prayer_method_find(S.method), .fajr_angle = S.fajr_angle, .isha_angle = S.isha_angle, .isha_min = S.isha_min, .hanafi = S.hanafi, .high_lat = S.high_lat, .hijri_adj = S.hijri_adj }; memcpy(c.adj, S.adj, sizeof c.adj); bool loc = S.located; app_unlock();
    if (!loc) return fail(status, 409, "Choose your city first.");
    static const char *const SHORT[12] = { "Muharram", "Safar", "Rabi I", "Rabi II", "Jumada I", "Jumada II", "Rajab", "Sha'ban", "Ramadan", "Shawwal", "Qi'dah", "Hijjah" };
    cJSON *a = cJSON_CreateArray(); int32_t d0 = days_from_civil(y, m, 1), n = (m == 12 ? days_from_civil(y + 1, 1, 1) : days_from_civil(y, m + 1, 1)) - d0;
    for (int d = 1; d <= n; d++) { time_t t[P_COUNT]; hijri_t h = hijri_from_date(y, m, d, c.hijri_adj); char hb[24]; snprintf(hb, sizeof hb, "%d %s", h.day, SHORT[(h.month + 11) % 12]); cJSON *e = cJSON_CreateObject(); cJSON_AddNumberToObject(e, "d", d); cJSON_AddStringToObject(e, "h", hb); if (prayer_times(&c, y, m, d, t)) cJSON_AddItemToObject(e, "t", times(t)); cJSON_AddItemToArray(a, e); }
    return done(a);
}

static char *hello(void) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "clock", "azan"); cJSON_AddNumberToObject(o, "api", 2); cJSON_AddStringToObject(o, "id", clock_id()); cJSON_AddStringToObject(o, "version", CLOCK_VERSION); return done(o); }
static char *phones(const char *me) {
    phone_t p[PHONES]; int n = pair_list(p); cJSON *a = cJSON_CreateArray();
    for (int i = 0; i < n; i++) { cJSON *e = cJSON_CreateObject(); cJSON_AddStringToObject(e, "id", p[i].id); cJSON_AddStringToObject(e, "name", p[i].name); cJSON_AddBoolToObject(e, "me", !strcmp(me, p[i].id)); cJSON_AddItemToArray(a, e); }
    return done(a);
}

// ---- for paired phones only ----
static char *sealed(const char *path, const char *body, const char *me, int *status) {
    *status = 200; bool post = body != NULL; char p[40]; const char *query = strchr(path, '?'); snprintf(p, sizeof p, "%.*s", query ? (int)(query - path) : (int)strlen(path), path); if (query) query++;
    if (!post) {
        if (!strcmp(p, "state")) return state();
        if (!strcmp(p, "settings")) { app_lock(); char *t = settings_to_json(&S); app_unlock(); return t; }
        if (!strcmp(p, "library")) return library();
        if (!strcmp(p, "phones")) return phones(me);
        if (!strcmp(p, "methods")) return methods();
        if (!strcmp(p, "month")) return month(query, status);
        if (!strcmp(p, "wifi/scan")) return plat_wifi_scan();
        return fail(status, 404, "Not found");
    }
    cJSON *o = body && *body ? cJSON_Parse(body) : cJSON_CreateObject(); if (!cJSON_IsObject(o)) { cJSON_Delete(o); return fail(status, 400, "The clock didn't understand that."); }
#define STR(k) cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, k))
#define FLAG(k) cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, k))
    char err[128] = "", *r = NULL; const char *f = STR("file"), *t = STR("title"), *u = STR("url"); const cJSON *v;
    if (!strcmp(p, "ticket")) {  // a pass to send one file, because files are too big to seal in memory
        v = cJSON_GetObjectItem(o, "size"); const char *to = STR("to"); char tk[33]; bool up = to && !strcmp(to, "update"), rec = to && !strncmp(to, "library/upload?", 15);
        if ((up || rec) && strlen(to) < 380 && cJSON_IsNumber(v) && v->valuedouble > 0 && v->valuedouble < 1e8) { char uri[400]; snprintf(uri, sizeof uri, "/api/%s", to); ticket_make(uri, (long)v->valuedouble, tk); cJSON *a = cJSON_CreateObject(); cJSON_AddStringToObject(a, "ticket", tk); r = done(a); } else r = fail(status, 400, "The clock can't take that file.");
    }
    else if (!strcmp(p, "phones/name")) r = STR("name") && pair_name(me, STR("name")) ? ok() : fail(status, 400, "Give the phone a name.");
    else if (!strcmp(p, "phones/remove")) { const char *id = STR("id"); r = id && pair_remove(id) ? ok() : fail(status, 404, "That phone isn't paired."); }
    else if (!strcmp(p, "settings")) { app_lock(); bool good = settings_from_json(&S, body && *body ? body : "{}"); app_unlock(); if (good) app_settings_changed(true); if (good) app_tick(plat_now()); r = good ? ok() : fail(status, 400, "Those settings weren't valid."); }
    else if (!strcmp(p, "library/download")) r = !u || !t || !*t ? fail(status, 400, "Give the recording a name and a link.") : lib_download(u, t, FLAG("fajr"), err, sizeof err) ? ok() : fail(status, 409, err);
    else if (!strcmp(p, "library/delete")) r = f && lib_delete(f) ? ok() : fail(status, 404, "That recording isn't on the clock.");
    else if (!strcmp(p, "library/edit")) { v = cJSON_GetObjectItem(o, "fajr"); r = f && lib_edit(f, t, cJSON_IsBool(v) ? cJSON_IsTrue(v) : -1) ? ok() : fail(status, 404, "That recording isn't on the clock."); }
    else if (!strcmp(p, "play")) { v = cJSON_GetObjectItem(o, "vol"); int vol = cJSON_IsNumber(v) ? v->valueint : 60; app_test(f ? f : "", vol < 1 ? 1 : vol > 100 ? 100 : vol); r = ok(); }
    else if (!strcmp(p, "stop")) { if (app_status().state != S_IDLE) app_stop_button(true); r = ok(); }
    else if (!strcmp(p, "lamp")) { app_lamp_toggle(); app_tick(plat_now()); r = ok(); }
    else if (!strcmp(p, "time")) { v = cJSON_GetObjectItem(o, "epoch"); if (cJSON_IsNumber(v) && v->valuedouble > 1.7e9 && v->valuedouble < 4.1e9) { plat_set_time((time_t)v->valuedouble); app_settings_changed(false); app_tick(plat_now()); r = ok(); } else r = fail(status, 400, "That time isn't valid."); }
    else if (!strcmp(p, "wifi")) { const char *ss = STR("ssid"), *pw = STR("pass"); if (ss && *ss && strlen(ss) <= 32 && (!pw || strlen(pw) <= 64)) { plat_wifi_join(ss, pw ? pw : ""); r = ok(); } else r = fail(status, 400, "Choose a Wi-Fi network."); }
    else r = fail(status, 404, "Not found");
    cJSON_Delete(o); return r;
}

// ---- for anyone on the network: who is this, pairing, and the sealed door ----
char *api_handle(const char *method, const char *path, const char *body, int *status) {
    *status = 200; bool post = !strcmp(method, "POST"); if (!post) return !strcmp(path, "/api/hello") ? hello() : fail(status, 404, "Not found");
    if (!strcmp(path, "/api/s")) { char *t = secure_call(body, sealed, status); return t ? t : fail(status, *status, *status == 409 ? "Start a new session." : "The clock didn't understand that."); }
    cJSON *o = cJSON_Parse(body ? body : ""); char *r; const char *a;
    if (!strcmp(path, "/api/open")) { char sid[33]; if (secure_open(STR("id"), sid)) { cJSON *x = cJSON_CreateObject(); cJSON_AddStringToObject(x, "sid", sid); r = done(x); } else r = fail(status, 401, "Pair this phone with the clock first."); }
    else if (!strcmp(path, "/api/pair") && (a = STR("a"))) {
        char b[131], c[65]; int s = pair_start(a, b, c); if (s == 200) { cJSON *x = cJSON_CreateObject(); cJSON_AddStringToObject(x, "b", b); cJSON_AddStringToObject(x, "c", c); cJSON_AddStringToObject(x, "id", clock_id()); r = done(x); }
        else r = fail(status, s, s == 429 ? "On the clock, open Settings, then Phone setup, and use the code you see there." : "The clock didn't understand that.");
    } else if (!strcmp(path, "/api/pair") && (a = STR("c"))) {
        char i[9]; int s = pair_finish(a, i); if (s == 200) { cJSON *x = cJSON_CreateObject(); cJSON_AddStringToObject(x, "id", i); r = done(x); }
        else r = fail(status, s, s == 403 ? "That code isn't right. Check the clock's screen." : s == 409 ? "This clock already has 8 phones. Remove one first." : "That took too long. Try again.");
    } else r = fail(status, 404, "Not found");
    cJSON_Delete(o); return r;
}
