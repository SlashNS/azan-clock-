// Reads MP3 files and measures how loud they are
#include "mp3.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "plat.h"
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

static bool skip_tags(FILE *f) {  // ID3v2 tags can hold a whole cover picture
    uint8_t h[10]; long p = 0;
    for (int i = 0; i < 4; i++) {
        if (fseek(f, p, SEEK_SET) || fread(h, 1, 10, f) != 10) return false;
        if (memcmp(h, "ID3", 3)) break;
        p += 10 + ((h[6] & 127) << 21 | (h[7] & 127) << 14 | (h[8] & 127) << 7 | (h[9] & 127)) + (h[5] & 16 ? 10 : 0);
    }
    return fseek(f, p, SEEK_SET) == 0;
}
mp3_t *mp3_open(const char *path, void *(*alloc)(size_t)) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    mp3_t *m = alloc(sizeof *m); void *w = alloc(mp3dec_scratch_size());
    if (!m || !w || !skip_tags(f)) { free(m); free(w); fclose(f); return NULL; }
    long at = ftell(f); fseek(f, 0, SEEK_END); long size = ftell(f); fseek(f, at, SEEK_SET);
    memset(m, 0, sizeof *m); m->f = f; m->size = size; m->dec.work = w; mp3dec_init(&m->dec); return m;
}
void mp3_close(mp3_t *m) { if (m) { fclose(m->f); free(m->dec.work); free(m); } }
void mp3_resync(mp3_t *m) { void *w = m->dec.work; memset(&m->dec, 0, sizeof m->dec); m->dec.work = w; }
long mp3_tell(const mp3_t *m) { return ftell(m->f) - m->len; }
int mp3_frame(mp3_t *m, int16_t *pcm) {
    for (;;) {
        if (m->len < MP3_IN / 2 && !m->eof) {
            memmove(m->in, m->in + m->off, m->len); m->off = 0;
            int n = (int)fread(m->in + m->len, 1, MP3_IN - m->len, m->f); if (n <= 0) m->eof = true; else m->len += n;
        }
        if (m->len < 4) return 0;
        mp3dec_frame_info_t i = {0}; int n = mp3dec_decode_frame(&m->dec, m->in + m->off, m->len, pcm, &i);
        if (!i.frame_bytes) { if (m->eof) return 0; if (m->len > MP3_IN - 64) { m->off += m->len - 32; m->len = 32; } else { int k = m->len; memmove(m->in, m->in + m->off, k); m->off = 0; int r = (int)fread(m->in + k, 1, MP3_IN - k, m->f); if (r <= 0) m->eof = true; else m->len += r; } continue; }
        m->off += i.frame_bytes; m->len -= i.frame_bytes;
        if (!i.hz) continue;  // rubbish between frames
        m->rate = i.hz; m->ch = i.channels;
        if (!n) { n = i.layer == 3 && i.hz < 32000 ? 576 : 1152; if (pcm) memset(pcm, 0, (size_t)n * i.channels * 2); }  // needs data from before we joined: keep time with silence
        return n;
    }
}

// Loudness as in ITU-R BS.1770 / EBU R128, on the mono mix the speaker plays. To save time it decodes 3 of every 9 seconds.
typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } bq_t;
static inline double bq(bq_t *q, double x) { double y = q->b0 * x + q->b1 * q->x1 + q->b2 * q->x2 - q->a1 * q->y1 - q->a2 * q->y2; q->x2 = q->x1; q->x1 = x; q->y2 = q->y1; q->y1 = y; return y; }
static void k_filters(bq_t f[2], double rate) {
    double K = tan(M_PI * 1681.974450955533 / rate), Q = 0.7071752369554196, Vh = pow(10, 3.999843853973347 / 20), Vb = pow(Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
    memset(f, 0, 2 * sizeof *f);
    f[0].b0 = (Vh + Vb * K / Q + K * K) / a0; f[0].b1 = 2 * (K * K - Vh) / a0; f[0].b2 = (Vh - Vb * K / Q + K * K) / a0; f[0].a1 = 2 * (K * K - 1) / a0; f[0].a2 = (1 - K / Q + K * K) / a0;
    K = tan(M_PI * 38.13547087602444 / rate); Q = 0.5003270373238773; a0 = 1 + K / Q + K * K;
    f[1].b0 = 1; f[1].b1 = -2; f[1].b2 = 1; f[1].a1 = 2 * (K * K - 1) / a0; f[1].a2 = (1 - K / Q + K * K) / a0;
}
bool mp3_analyse(const char *path, mp3_info_t *out, void (*progress)(float)) {
    mp3_t *m = mp3_open(path, plat_big_alloc); if (!m) return false;
    int16_t *pcm = plat_big_alloc(MINIMP3_MAX_SAMPLES_PER_FRAME * 2); struct { uint32_t n; double e; } *H = plat_big_alloc(800 * sizeof *H);
    if (!pcm || !H) { free(pcm); free(H); mp3_close(m); return false; }
    memset(H, 0, 800 * sizeof *H); memset(out, 0, sizeof *out);
    bq_t f[2]; double part[4] = {0}, sum = 0, total = 0, peak = 0; int k = 0, have = 0, skip = 0, frames = 0, hop = 0; bool on = false; long start = mp3_tell(m);
    for (;;) {
        double t = m->rate ? total / m->rate : 0; bool want = fmod(t, 9.0) < 3.0;
        if (want && !on) { mp3_resync(m); skip = 3; have = k = 0; sum = 0; if (m->rate) k_filters(f, m->rate); }
        on = want; int n = mp3_frame(m, want ? pcm : NULL); if (!n) break;
        if (!frames++) { k_filters(f, m->rate); hop = m->rate / 10; out->rate = m->rate; }
        if (m->rate != out->rate) continue;
        total += n; if (progress && frames % 64 == 0) { progress((float)(mp3_tell(m) - start) / (float)(m->size - start + 1)); plat_sleep_ms(1); }
        if (!want) continue;
        if (skip) { skip--; continue; }
        for (int i = 0; i < n; i++) {
            double x = (m->ch == 2 ? (pcm[2 * i] + pcm[2 * i + 1]) * 0.5 : pcm[i]) / 32768.0, a = fabs(x); if (a > peak) peak = a;
            x = bq(&f[1], bq(&f[0], x)); sum += x * x;
            if (++k >= hop) {  // a 400 ms block every 100 ms
                part[have++ & 3] = sum; sum = 0; k = 0;
                if (have >= 4) { double z = (part[0] + part[1] + part[2] + part[3]) / (4.0 * hop), L = z > 0 ? -0.691 + 10 * log10(z) : -99; int b = (int)((L + 70) * 10); if (L >= -70) { if (b > 799) b = 799; H[b].n++; H[b].e += z; } }
            }
        }
    }
    double e = 0; uint32_t n = 0; for (int i = 0; i < 800; i++) { e += H[i].e; n += H[i].n; }
    double gate = n ? -0.691 + 10 * log10(e / n) - 10 : 0; e = 0; uint32_t q = 0; for (int i = 0; i < 800; i++) if (i / 10.0 - 70 >= gate) { e += H[i].e; q += H[i].n; }
    out->secs = m->rate ? (int)(total / m->rate + 0.5) : 0; out->lufs = q ? (float)(-0.691 + 10 * log10(e / q)) : -70; out->peak = peak > 0 ? (float)(20 * log10(peak)) : -90;
    free(pcm); free(H); mp3_close(m); return out->secs >= 2 && frames > 40 && q;
}
float mp3_gain(const mp3_info_t *i) {
    float g = -14 - i->lufs, room = 2 - i->peak;  // the player rounds off the last 2 dB
    if (g > room) g = room;
    return g > 12 ? 12 : g < -14 ? -14 : g;
}
