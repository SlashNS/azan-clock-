// Plays a recording, or a built-in chime when there is none, on its own thread
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "mp3.h"
#include "plat.h"

typedef struct { bool chime; char path[200]; float gain; int vol, fade, repeat; } req_t;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static req_t next_req; static bool pending, stopping, busy; static float pos;

static bool should_stop(void) { pthread_mutex_lock(&mx); bool s = stopping || pending; pthread_mutex_unlock(&mx); return s; }
static float db(float d) { return powf(10, d / 20); }

typedef struct { float gain, env, step, hx, hy, hb, ha; int fade_n, n, out_n; bool closing; } mix_t;
static void mix_begin(mix_t *m, const req_t *r, int rate) {
    memset(m, 0, sizeof *m); m->gain = db(r->gain); m->fade_n = r->fade * rate; m->env = r->fade ? db(-26) : 1; m->step = r->fade ? powf(10, 26.0f / 20 / (float)m->fade_n) : 1;
    m->ha = 1 / (1 + 2 * (float)M_PI * 80 / (float)rate);  // gentle low cut: the small speaker can't play those notes anyway
}
// gain, fades and a soft ceiling. False when a fade-out has finished.
static bool mix_block(mix_t *m, float *x, int16_t *out, int n, int rate) {
    if (!m->closing && should_stop()) { m->closing = true; m->out_n = rate / 3; }
    for (int i = 0; i < n; i++) {
        float y = m->ha * (m->hy + x[i] - m->hx); m->hx = x[i]; m->hy = y; y *= m->gain * m->env;
        if (m->n < m->fade_n) { m->n++; m->env *= m->step; }
        if (m->closing) { y *= (float)m->out_n / (rate / 3.0f); if (m->out_n > 0) m->out_n--; }
        float a = fabsf(y); if (a > 0.8f) { a = 0.8f + 0.2f * tanhf((a - 0.8f) / 0.2f); y = y < 0 ? -a : a; }
        out[i] = (int16_t)(y * 32000);
    }
    return !(m->closing && m->out_n <= 0);
}

static bool play_mp3(const req_t *r) {
    mp3_t *f = mp3_open(r->path, plat_fast_alloc); if (!f) return false;
    int16_t *pcm = malloc(MINIMP3_MAX_SAMPLES_PER_FRAME * 2); float *x = malloc(1152 * sizeof *x); mix_t m; int rate = 0; double done = 0; bool first = true, ok = pcm && x;
    while (ok) {
        long start = mp3_tell(f); int n;
        while ((n = mp3_frame(f, pcm)) > 0) {
            if (f->rate != rate) { if (rate) plat_audio_close(); if (!plat_audio_open(f->rate)) { ok = false; break; } rate = f->rate; if (first) mix_begin(&m, r, rate); first = false; }
            for (int i = 0; i < n; i++) x[i] = (f->ch == 2 ? (pcm[2 * i] + pcm[2 * i + 1]) * 0.5f : pcm[i]) / 32768.0f;
            bool more = mix_block(&m, x, pcm, n, rate); plat_audio_write(pcm, n); done += (double)n / rate;
            pos = (float)(mp3_tell(f) - start) / (float)(f->size - start + 1);
            if (!more) { ok = false; break; }
        }
        if (first || !ok || done >= r->repeat) break;  // alarms start the recording again
        mp3_close(f); f = mp3_open(r->path, plat_fast_alloc); if (!f) break;
    }
    if (rate) plat_audio_close();
    mp3_close(f); free(pcm); free(x); return !first;
}

// Eight soft bell notes, then a rest
static void play_chime(const req_t *r) {
    enum { RATE = 22050, BLOCK = 512, V = 12 };
    static const float NOTE[] = { 587.33f, 739.99f, 880.0f, 1174.66f, 880.0f, 1108.73f, 1174.66f, 1479.98f }, PART[] = { 1, 2.01f, 3.02f }, LEVEL[] = { 1, 0.42f, 0.16f }, TAIL[] = { 1.7f, 0.9f, 0.4f };
    typedef struct { float a, b, y1, y2; } osc_t; osc_t *o = calloc(V, sizeof *o); float *x = malloc(BLOCK * sizeof *x); int16_t *out = malloc(BLOCK * 2);
    if (o && x && out && plat_audio_open(RATE)) {
        mix_t m; mix_begin(&m, r, RATE); int total = (r->repeat > 0 ? r->repeat : 30) * RATE, slot = 0;
        for (int t = 0; t < total; t += BLOCK) {
            for (int i = 0; i < BLOCK; i++) {
                int at = (t + i) % (RATE * 9), step = at / (RATE * 4 / 5);
                if (at % (RATE * 4 / 5) == 0 && step < 8) for (int p = 0; p < 3; p++) {
                    float w = 2 * (float)M_PI * NOTE[step] * PART[p] / RATE, d = expf(-1 / (TAIL[p] * RATE)); osc_t *q = &o[slot++ % V];
                    q->a = 2 * d * cosf(w); q->b = d * d; q->y1 = 0; q->y2 = -0.2f * LEVEL[p] * sinf(w);  // a decaying sine
                }
                float s = 0; for (int k = 0; k < V; k++) { float y = o[k].a * o[k].y1 - o[k].b * o[k].y2; o[k].y2 = o[k].y1; o[k].y1 = y; s += y; }
                x[i] = s;
            }
            pos = (float)t / (float)total; bool more = mix_block(&m, x, out, BLOCK, RATE); plat_audio_write(out, BLOCK); if (!more) break;
        }
        plat_audio_close();
    }
    free(o); free(x); free(out);
}

static void run(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&mx); while (!pending) { busy = false; pthread_cond_wait(&cv, &mx); }
        req_t r = next_req; pending = stopping = false; busy = true; pos = 0; pthread_mutex_unlock(&mx);
        plat_audio_volume(r.vol);
        if (r.chime || !play_mp3(&r)) { r.gain = 0; play_chime(&r); }  // never stay silent because a file is missing
    }
}
void player_init(void) { plat_thread(run, NULL, "player", 8192, 15); }
void player_play(const char *path, float gain, int vol, int fade, int repeat) {
    pthread_mutex_lock(&mx); memset(&next_req, 0, sizeof next_req);
    next_req.chime = !path; if (path) strncpy(next_req.path, path, sizeof next_req.path - 1);
    next_req.gain = gain; next_req.vol = vol; next_req.fade = fade; next_req.repeat = repeat; pending = busy = true; pthread_cond_signal(&cv); pthread_mutex_unlock(&mx);
}
void player_stop(void) { pthread_mutex_lock(&mx); if (busy) stopping = true; pending = false; pthread_mutex_unlock(&mx); }
bool player_busy(void) { pthread_mutex_lock(&mx); bool b = busy; pthread_mutex_unlock(&mx); return b; }
float player_pos(void) { return pos; }
void player_set_volume(int v) { plat_audio_volume(v); }
