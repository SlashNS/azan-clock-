// The azan recordings on the clock: list, download, upload, delete
#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app.h"
#include "cJSON.h"
#include "plat.h"

#define MAX_FILE (24 * 1024 * 1024)
static azan_t L[LIB_MAX]; static int count; static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static job_t job; static struct { int kind; char url[400], tmp[160], title[TITLE_LEN]; bool fajr; } todo;  // kind 1 download, 2 add an uploaded file, 3 look for new files

static void full(char *out, size_t n, bool sd, const char *file) { const char *d = plat_dir(sd); snprintf(out, n, "%s/%s", d ? d : "/none", file); }
bool lib_path(const azan_t *a, char *out, size_t n) { if (a->sd && !plat_dir(true)) return false; full(out, n, a->sd, a->file); return true; }
static bool exists(bool sd, const char *file, int *size) { char p[200]; struct stat st; if (!plat_dir(sd)) return false; full(p, sizeof p, sd, file); if (stat(p, &st)) return false; if (size) *size = (int)st.st_size; return true; }

static void save_index(void) {  // call with mx held
    cJSON *a = cJSON_CreateArray();
    for (int i = 0; i < count; i++) {
        cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "file", L[i].file); cJSON_AddStringToObject(o, "title", L[i].title); cJSON_AddBoolToObject(o, "fajr", L[i].fajr); cJSON_AddBoolToObject(o, "sd", L[i].sd);
        cJSON_AddNumberToObject(o, "gain", (int)(L[i].gain * 10) / 10.0); cJSON_AddNumberToObject(o, "secs", L[i].secs); cJSON_AddNumberToObject(o, "size", L[i].size); cJSON_AddItemToArray(a, o);
    }
    char *t = cJSON_PrintUnformatted(a), p[200], q[200]; cJSON_Delete(a); if (!t) return;
    full(p, sizeof p, false, "library.new"); full(q, sizeof q, false, "library.json");
    FILE *f = fopen(p, "wb"); bool ok = f && fwrite(t, 1, strlen(t), f) == strlen(t); if (f && fclose(f)) ok = false;
    if (ok) { remove(q); rename(p, q); }
    free(t);
}
static char *read_all(const char *path) { FILE *f = fopen(path, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *b = n >= 0 && n < 65536 ? malloc(n + 1) : NULL; if (b) b[fread(b, 1, n, f)] = 0; fclose(f); return b; }

int lib_count(void) { pthread_mutex_lock(&mx); int n = count; pthread_mutex_unlock(&mx); return n; }
bool lib_get(int i, azan_t *o) { pthread_mutex_lock(&mx); bool ok = i >= 0 && i < count; if (ok) *o = L[i]; pthread_mutex_unlock(&mx); return ok; }
bool lib_find(const char *file, azan_t *o) { bool ok = false; pthread_mutex_lock(&mx); for (int i = 0; i < count && !ok; i++) if (*file && !strcmp(L[i].file, file)) { ok = true; if (o) *o = L[i]; } pthread_mutex_unlock(&mx); return ok; }
bool lib_has_title(const char *title) { bool ok = false; pthread_mutex_lock(&mx); for (int i = 0; i < count && !ok; i++) ok = !strcmp(L[i].title, title); pthread_mutex_unlock(&mx); return ok; }
job_t lib_job(void) { pthread_mutex_lock(&mx); job_t j = job; pthread_mutex_unlock(&mx); return j; }

static void set_job(bool busy, bool ok, int pct, const char *msg) { pthread_mutex_lock(&mx); if (job.busy && !busy && *job.title) job.done++; job.busy = busy; job.ok = ok; job.pct = pct; if (msg) snprintf(job.msg, sizeof job.msg, "%s", msg); pthread_mutex_unlock(&mx); }
static void checking(float p) { set_job(true, true, 88 + (int)(p * 12), "Checking the recording and its loudness"); }
static bool start_job(int kind, const char *title, char *err, size_t n) {  // on success mx stays locked, for the caller to fill in todo
    pthread_mutex_lock(&mx);
    if (job.busy) { pthread_mutex_unlock(&mx); if (err) snprintf(err, n, "The clock is still working on another recording. Try again in a minute."); return false; }
    memset(&todo, 0, sizeof todo); todo.kind = kind; job.busy = job.ok = true; job.pct = 0; job.msg[0] = 0; snprintf(job.title, sizeof job.title, "%s", title); return true;
}

static void slug(const char *title, char *out, bool sd) {
    char b[40]; int n = 0; for (const char *s = title; *s && n < 36; s++) { if (isalnum((unsigned char)*s) && (unsigned char)*s < 128) b[n++] = (char)tolower((unsigned char)*s); else if (n && b[n - 1] != '-') b[n++] = '-'; }
    while (n && b[n - 1] == '-') n--;
    b[n] = 0; if (!n) strcpy(b, "azan");
    snprintf(out, FILE_LEN, "%s.mp3", b); for (int i = 2; exists(sd, out, NULL) || exists(!sd, out, NULL); i++) snprintf(out, FILE_LEN, "%s-%d.mp3", b, i);
}
static void adopt(const char *tmp, const char *title, bool fajr, bool sd, const char *keep) {
    mp3_info_t in; azan_t a = {0}; char p[200];
    if (!mp3_analyse(tmp, &in, checking)) { if (!keep) remove(tmp); set_job(false, false, 0, "That isn't an MP3 recording the clock can play."); return; }
    a.sd = sd; a.fajr = fajr; a.gain = mp3_gain(&in); a.secs = in.secs; snprintf(a.title, sizeof a.title, "%s", title);
    if (keep) snprintf(a.file, sizeof a.file, "%s", keep); else { slug(title, a.file, sd); full(p, sizeof p, sd, a.file); if (rename(tmp, p)) { remove(tmp); set_job(false, false, 0, "The clock couldn't save the recording."); return; } }
    exists(sd, a.file, &a.size); pthread_mutex_lock(&mx); bool room = count < LIB_MAX; if (room) { L[count++] = a; save_index(); } pthread_mutex_unlock(&mx);
    set_job(false, room, 100, room ? "Ready" : "The library is full. Delete a recording first.");
    if (!room && !keep) { full(p, sizeof p, sd, a.file); remove(p); }
}

typedef struct { FILE *f; int64_t got; char why[96]; bool sd; } dl_t;
static bool sink(void *ctx, const void *d, int n, int64_t total) {
    dl_t *k = ctx;
    if (!k->got && total > 0 && total > plat_free(k->sd) - 65536) { snprintf(k->why, sizeof k->why, "Not enough room. Delete a recording, or add a microSD card."); return false; }
    if (total > MAX_FILE || k->got + n > MAX_FILE) { snprintf(k->why, sizeof k->why, "That file is too large (over 24 MB)."); return false; }
    if ((int)fwrite(d, 1, n, k->f) != n) { snprintf(k->why, sizeof k->why, "The clock ran out of room."); return false; }
    k->got += n; set_job(true, true, total > 0 ? (int)(k->got * 87 / total) : 40, "Downloading"); return true;
}
static bool playable(const char *name) { size_t n = strlen(name); return n > 4 && n < FILE_LEN && !strcasecmp(name + n - 4, ".mp3") && name[0] != '.' && !name[strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-")]; }
static void find_new(bool sd) {  // files copied onto the card by hand
    const char *dir = plat_dir(sd); DIR *d = dir ? opendir(dir) : NULL; if (!d) return;
    char names[LIB_MAX][FILE_LEN]; int n = 0; struct dirent *e; while ((e = readdir(d)) && n < LIB_MAX) if (playable(e->d_name) && !lib_find(e->d_name, NULL)) snprintf(names[n++], FILE_LEN, "%.*s", FILE_LEN - 1, e->d_name);
    closedir(d);
    for (int i = 0; i < n; i++) {
        char p[200], t[TITLE_LEN]; full(p, sizeof p, sd, names[i]); snprintf(t, sizeof t, "%.*s", (int)strlen(names[i]) - 4, names[i]); for (char *c = t; *c; c++) if (*c == '-' || *c == '_') *c = ' ';
        t[0] = (char)toupper((unsigned char)t[0]); bool f = strstr(t, "fajr") || strstr(t, "Fajr"); adopt(p, t, f, sd, names[i]);
    }
}
static void run(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&mx); while (!todo.kind) pthread_cond_wait(&cv, &mx);
        __typeof__(todo) t = todo; todo.kind = 0; pthread_mutex_unlock(&mx);
        if (t.kind == 1) {
            char tmp[200], err[96] = ""; dl_t k = { .sd = plat_dir(true) != NULL }; full(tmp, sizeof tmp, k.sd, "incoming.part"); k.f = fopen(tmp, "wb");
            if (!k.f) { set_job(false, false, 0, "The clock couldn't save the recording."); continue; }
            set_job(true, true, 0, "Connecting"); bool ok = plat_download(t.url, sink, &k, err, sizeof err); if (fclose(k.f)) ok = false;
            if (!ok || !k.got) { remove(tmp); set_job(false, false, 0, k.why[0] ? k.why : err[0] ? err : "The download didn't finish. Check the link and the Wi-Fi."); continue; }
            adopt(tmp, t.title, t.fajr, k.sd, NULL);
        } else if (t.kind == 2) adopt(t.tmp, t.title, t.fajr, plat_dir(true) != NULL, NULL);
        else { find_new(false); find_new(true); set_job(false, true, 0, ""); }
    }
}
void lib_init(void) {
    char p[200]; full(p, sizeof p, false, "library.json"); char *t = read_all(p); if (!t) { full(p, sizeof p, false, "library.new"); t = read_all(p); }
    cJSON *a = t ? cJSON_Parse(t) : NULL, *o; free(t);
    cJSON_ArrayForEach(o, a) if (count < LIB_MAX) {
        azan_t z = {0}; const char *f = cJSON_GetStringValue(cJSON_GetObjectItem(o, "file")), *n = cJSON_GetStringValue(cJSON_GetObjectItem(o, "title")); if (!f || !n || !playable(f)) continue;
        snprintf(z.file, sizeof z.file, "%s", f); snprintf(z.title, sizeof z.title, "%s", n); z.fajr = cJSON_IsTrue(cJSON_GetObjectItem(o, "fajr")); z.sd = cJSON_IsTrue(cJSON_GetObjectItem(o, "sd"));
        const cJSON *g = cJSON_GetObjectItem(o, "gain"), *s = cJSON_GetObjectItem(o, "secs"); z.gain = g ? (float)g->valuedouble : 0; z.secs = s ? s->valueint : 0; if (exists(z.sd, z.file, &z.size)) L[count++] = z;
    }
    cJSON_Delete(a); for (int sd = 0; sd < 2; sd++) if (plat_dir(sd)) { full(p, sizeof p, sd, "incoming.part"); remove(p); full(p, sizeof p, sd, "upload.part"); remove(p); }
    plat_thread(run, NULL, "library", 12288, 3);
    if (start_job(3, "", NULL, 0)) { pthread_cond_signal(&cv); pthread_mutex_unlock(&mx); }
}
bool lib_download(const char *url, const char *title, bool fajr, char *err, size_t n) {
    if (strncmp(url, "http://", 7) && strncmp(url, "https://", 8)) { snprintf(err, n, "The link has to start with http:// or https://"); return false; }
    if (strlen(url) >= sizeof todo.url) { snprintf(err, n, "That link is too long."); return false; }
    if (!start_job(1, title, err, n)) return false;
    snprintf(todo.url, sizeof todo.url, "%s", url); snprintf(todo.title, sizeof todo.title, "%s", title); todo.fajr = fajr; pthread_cond_signal(&cv); pthread_mutex_unlock(&mx); return true;
}
bool lib_upload_begin(char *tmp, size_t n, int64_t size, char *err, size_t en) {
    bool sd = plat_dir(true) != NULL; if (size > MAX_FILE) { snprintf(err, en, "That file is too large (over 24 MB)."); return false; }
    if (size > plat_free(sd) - 65536) { snprintf(err, en, "Not enough room. Delete a recording, or add a microSD card."); return false; }
    if (!start_job(0, "", err, en)) return false;
    snprintf(job.msg, sizeof job.msg, "Receiving the file"); pthread_mutex_unlock(&mx); full(tmp, n, sd, "upload.part"); return true;
}
bool lib_upload_end(const char *tmp, const char *title, bool fajr, bool ok) {
    if (!ok) { remove(tmp); pthread_mutex_lock(&mx); snprintf(job.title, sizeof job.title, "%s", title); pthread_mutex_unlock(&mx); set_job(false, false, 0, "The upload didn't finish."); return false; }
    pthread_mutex_lock(&mx); todo.kind = 2; snprintf(todo.tmp, sizeof todo.tmp, "%s", tmp); snprintf(todo.title, sizeof todo.title, "%s", title); todo.fajr = fajr; snprintf(job.title, sizeof job.title, "%s", title); pthread_cond_signal(&cv); pthread_mutex_unlock(&mx); return true;
}
bool lib_delete(const char *file) {
    bool ok = false; char p[200]; pthread_mutex_lock(&mx);
    for (int i = 0; i < count; i++) if (!strcmp(L[i].file, file)) { if (lib_path(&L[i], p, sizeof p)) remove(p); memmove(&L[i], &L[i + 1], (count - i - 1) * sizeof *L); count--; ok = true; save_index(); break; }
    pthread_mutex_unlock(&mx); return ok;
}
bool lib_edit(const char *file, const char *title, int fajr) {
    bool ok = false; pthread_mutex_lock(&mx);
    for (int i = 0; i < count; i++) if (!strcmp(L[i].file, file)) { if (title && *title) snprintf(L[i].title, sizeof L[i].title, "%s", title); if (fajr >= 0) L[i].fajr = fajr; ok = true; save_index(); break; }
    pthread_mutex_unlock(&mx); return ok;
}
bool azan_for(int p, azan_t *out) {
    char want[FILE_LEN]; app_lock(); strcpy(want, S.p[p].azan); app_unlock();
    if (lib_find(want, out)) return true;
    int best = -1; pthread_mutex_lock(&mx);
    // The Fajr azan has an extra line, so it never plays by itself at another prayer
    for (int i = 0; i < count && best < 0; i++) if (L[i].fajr == (p == 0)) best = i;
    if (best < 0 && p == 0 && count) best = 0;
    if (best >= 0) *out = L[best];
    pthread_mutex_unlock(&mx); return best >= 0;
}
