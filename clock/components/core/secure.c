// The private link between the clock and its phones.
//
// Pairing: SPAKE2 on P-256 (RFC 9382) with the six digits on the clock's screen. Someone listening learns nothing
// about the code or the key, and someone in the middle gets one guess per try, five tries a minute.
// After that every request and answer is sealed with AES-256-GCM under a key made for one session, and numbered,
// so it can't be read, changed or played again. The phone's side is app/src/link.ts.
#include "secure.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "mbedtls/base64.h"
#include "mbedtls/ecp.h"
#include "mbedtls/gcm.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"
#include "plat.h"

#define SHOWN_MS 60000    // a code works for a minute after it leaves the screen
#define LOCK_MS 60000     // and rests for a minute after five tries
#define SESSIONS 12
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
typedef struct { phone_t p; uint8_t key[32]; } entry_t;
typedef struct { bool used, proven; char phone[9]; uint8_t sid[16], key[32]; uint64_t top, seen; int64_t last; } session_t;
static entry_t ph[PHONES]; static session_t ses[SESSIONS]; static int count, tries; static char code[7], id[9]; static int64_t until, locked;
static struct { bool on; int64_t until; uint8_t expect[32], key[32]; } pend;
static struct { char secret[33], uri[400]; long size; int64_t until; } tick[4];

static int rng(void *c, unsigned char *b, size_t n) { (void)c; plat_random(b, n); return 0; }
static void hex(const uint8_t *b, size_t n, char *o) { for (size_t i = 0; i < n; i++) sprintf(o + 2 * i, "%02x", b[i]); }
static int nib(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static bool unhex(const char *s, uint8_t *o, size_t n) { if (!s || strlen(s) != 2 * n) return false; for (size_t i = 0; i < n; i++) { int a = nib(s[2 * i]), b = nib(s[2 * i + 1]); if (a < 0 || b < 0) return false; o[i] = (uint8_t)(a << 4 | b); } return true; }
static bool same(const void *a, const void *b, size_t n) { const volatile uint8_t *x = a, *y = b; uint8_t d = 0; while (n--) d |= *x++ ^ *y++; return !d; }  // takes the same time wherever they differ
void clock_hmac(const uint8_t *key, size_t kn, const void *a, size_t an, const void *b, size_t bn, uint8_t out[32]) {
    uint8_t k[64] = { 0 }, p[64]; if (kn > 64) mbedtls_sha256(key, kn, k, 0); else memcpy(k, key, kn);
    mbedtls_sha256_context c; mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0); for (int i = 0; i < 64; i++) p[i] = k[i] ^ 0x36;
    mbedtls_sha256_update(&c, p, 64); if (an) mbedtls_sha256_update(&c, a, an); if (bn) mbedtls_sha256_update(&c, b, bn);
    mbedtls_sha256_finish(&c, out);
    mbedtls_sha256_starts(&c, 0); for (int i = 0; i < 64; i++) p[i] = k[i] ^ 0x5C;
    mbedtls_sha256_update(&c, p, 64); mbedtls_sha256_update(&c, out, 32); mbedtls_sha256_finish(&c, out); mbedtls_sha256_free(&c); mbedtls_platform_zeroize(k, 64); mbedtls_platform_zeroize(p, 64);
}

// ---- SPAKE2, the clock's side (B) ----
static const char M_HEX[] = "02886e2f97ace46e55ba9dd7242579f2993b64e16ef3dcab95afd497333d8fa12f", N_HEX[] = "03d8bbd6c639c62937b04d997f38c3770719c629d7014d49a24b4f98baa1292b49";
static size_t part(uint8_t *t, size_t o, const void *d, size_t n) { memset(t + o, 0, 8); t[o] = (uint8_t)n; memcpy(t + o + 8, d, n); return o + 8 + n; }
bool spake2_b(const char *ida, const char *idb, const uint8_t w32[32], const uint8_t *fixed_y, const uint8_t pa[65], uint8_t pb[65], uint8_t ke[16], uint8_t ca[32], uint8_t cb[32]) {
    mbedtls_ecp_group g; mbedtls_ecp_point m, n, a, t, k; mbedtls_mpi w, y, one, neg; uint8_t c[33], kb[65]; size_t len; bool ok = false;
    mbedtls_ecp_group_init(&g); mbedtls_ecp_point_init(&m); mbedtls_ecp_point_init(&n); mbedtls_ecp_point_init(&a); mbedtls_ecp_point_init(&t); mbedtls_ecp_point_init(&k); mbedtls_mpi_init(&w); mbedtls_mpi_init(&y); mbedtls_mpi_init(&one); mbedtls_mpi_init(&neg);
#define DO(x) do { if ((x) != 0) goto out; } while (0)
    DO(mbedtls_ecp_group_load(&g, MBEDTLS_ECP_DP_SECP256R1)); DO(!unhex(M_HEX, c, 33)); DO(mbedtls_ecp_point_read_binary(&g, &m, c, 33)); DO(!unhex(N_HEX, c, 33)); DO(mbedtls_ecp_point_read_binary(&g, &n, c, 33));
    DO(mbedtls_ecp_point_read_binary(&g, &a, pa, 65)); DO(mbedtls_ecp_check_pubkey(&g, &a)); DO(mbedtls_mpi_read_binary(&w, w32, 32)); DO(mbedtls_mpi_cmp_int(&w, 0) == 0);
    if (fixed_y) DO(mbedtls_mpi_read_binary(&y, fixed_y, 32)); else DO(mbedtls_ecp_gen_privkey(&g, &y, rng, NULL));
    DO(mbedtls_mpi_lset(&one, 1)); DO(mbedtls_mpi_lset(&neg, -1));
    DO(mbedtls_ecp_mul(&g, &k, &w, &n, rng, NULL)); DO(mbedtls_ecp_mul(&g, &t, &y, &g.G, rng, NULL)); DO(mbedtls_ecp_muladd(&g, &t, &one, &k, &one, &t)); DO(mbedtls_ecp_point_write_binary(&g, &t, MBEDTLS_ECP_PF_UNCOMPRESSED, &len, pb, 65)); DO(len != 65);  // pB = w*N + y*G
    DO(mbedtls_ecp_mul(&g, &t, &w, &m, rng, NULL)); DO(mbedtls_ecp_muladd(&g, &t, &one, &a, &neg, &t)); DO(mbedtls_ecp_is_zero(&t)); DO(mbedtls_ecp_mul(&g, &k, &y, &t, rng, NULL)); DO(mbedtls_ecp_point_write_binary(&g, &k, MBEDTLS_ECP_PF_UNCOMPRESSED, &len, kb, 65)); DO(len != 65);  // K = y*(pA - w*M)
    uint8_t tt[400], h[32], prk[32], kc[32]; size_t o = 0; o = part(tt, o, ida, strlen(ida)); o = part(tt, o, idb, strlen(idb)); o = part(tt, o, pa, 65); o = part(tt, o, pb, 65); o = part(tt, o, kb, 65); o = part(tt, o, w32, 32);
    mbedtls_sha256(tt, o, h, 0); memcpy(ke, h, 16); static const uint8_t zero[32]; clock_hmac(zero, 32, h + 16, 16, NULL, 0, prk); clock_hmac(prk, 32, "ConfirmationKeys\x01", 17, NULL, 0, kc);  // HKDF
    clock_hmac(kc, 16, tt, o, NULL, 0, ca); clock_hmac(kc + 16, 16, tt, o, NULL, 0, cb); mbedtls_platform_zeroize(tt, sizeof tt); mbedtls_platform_zeroize(h, 32); mbedtls_platform_zeroize(prk, 32); mbedtls_platform_zeroize(kc, 32); ok = true;
out:
    mbedtls_platform_zeroize(kb, 65); mbedtls_mpi_free(&neg); mbedtls_mpi_free(&one); mbedtls_mpi_free(&y); mbedtls_mpi_free(&w); mbedtls_ecp_point_free(&k); mbedtls_ecp_point_free(&t); mbedtls_ecp_point_free(&a); mbedtls_ecp_point_free(&n); mbedtls_ecp_point_free(&m); mbedtls_ecp_group_free(&g); return ok;
}
// The code as a number below the curve's order. The clock's own id goes in too, so one code can't be tried on another clock.
static void code_number(const char *c, uint8_t w[32]) { char t[48]; int n = snprintf(t, sizeof t, "azan-pair %s %s", id, c); mbedtls_sha256((const uint8_t *)t, (size_t)n, w, 0); w[0] &= 0x7F; w[31] |= 1; }

// ---- paired phones ----
static void store(void) {
    cJSON *a = cJSON_CreateArray(); char h[65];
    for (int i = 0; i < count; i++) { cJSON *e = cJSON_CreateObject(); hex(ph[i].key, 32, h); cJSON_AddStringToObject(e, "id", ph[i].p.id); cJSON_AddStringToObject(e, "name", ph[i].p.name); cJSON_AddStringToObject(e, "key", h); cJSON_AddItemToArray(a, e); }
    char *t = cJSON_PrintUnformatted(a); cJSON_Delete(a); if (t) { plat_save("phones", t); mbedtls_platform_zeroize(t, strlen(t)); } free(t);
}
static void set_name(char *o, size_t n, const char *s) {  // whole letters only, no control characters
    size_t k = 0; while (*s) { unsigned char c = (unsigned char)*s; size_t w = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; if (strnlen(s, w) < w || k + w >= n) break; if (c >= 32 && c != 127) { memcpy(o + k, s, w); k += w; } s += w; }
    o[k] = 0; if (!k) snprintf(o, n, "Phone");
}
void secure_init(void) {
    char *t = plat_load("id"); if (t && strlen(t) == 8) strcpy(id, t); else { uint8_t r[4]; plat_random(r, 4); hex(r, 4, id); plat_save("id", id); } free(t);
    t = plat_load("phones"); cJSON *a = t ? cJSON_Parse(t) : NULL, *e; free(t); count = 0;
    cJSON_ArrayForEach(e, a) {
        const char *i = cJSON_GetStringValue(cJSON_GetObjectItem(e, "id")), *n = cJSON_GetStringValue(cJSON_GetObjectItem(e, "name")); if (count >= PHONES || !i || strlen(i) != 8 || !unhex(cJSON_GetStringValue(cJSON_GetObjectItem(e, "key")), ph[count].key, 32)) continue;
        strcpy(ph[count].p.id, i); set_name(ph[count].p.name, sizeof ph[0].p.name, n ? n : ""); count++;
    }
    cJSON_Delete(a);
}
const char *clock_id(void) { return id; }
bool pair_show(char out[7]) {
    int64_t now = plat_up_ms(); pthread_mutex_lock(&mx); bool ok = now >= locked;
    if (ok) { if (!*code || now > until) { uint32_t r; do plat_random(&r, 4); while (r >= 4294000000u); snprintf(code, sizeof code, "%06u", (unsigned)(r % 1000000u)); tries = 0; pend.on = false; } until = now + SHOWN_MS; strcpy(out, code); } else out[0] = 0;
    pthread_mutex_unlock(&mx); return ok;
}
// Step 1: the phone sends its half. Every start counts as a try, because the answer lets a stranger test one code.
int pair_start(const char *a, char b[131], char confirm[65]) {
    uint8_t pa[65], pb[65], w[32], ke[16], ca[32], cb[32]; if (!unhex(a, pa, 65)) return 400;
    int64_t now = plat_up_ms(); pthread_mutex_lock(&mx); if (now < locked || !*code || now > until) { pthread_mutex_unlock(&mx); return 429; }
    if (++tries > 5) { code[0] = 0; pend.on = false; locked = now + LOCK_MS; pthread_mutex_unlock(&mx); return 429; }
    code_number(code, w); pend.on = false; pthread_mutex_unlock(&mx);
    if (!spake2_b("phone", id, w, NULL, pa, pb, ke, ca, cb)) return 400;
    pthread_mutex_lock(&mx); memcpy(pend.expect, ca, 32); clock_hmac(ke, 16, "azan-clock link v1", 18, NULL, 0, pend.key); pend.until = now + 30000; pend.on = true; pthread_mutex_unlock(&mx);
    hex(pb, 65, b); hex(cb, 32, confirm); mbedtls_platform_zeroize(ke, 16); mbedtls_platform_zeroize(w, 32); return 200;
}
// Step 2: the phone proves it had the right code
int pair_finish(const char *c, char pid[9]) {
    uint8_t ca[32]; if (!unhex(c, ca, 32)) return 400;
    int r = 200; pthread_mutex_lock(&mx);
    if (!pend.on || plat_up_ms() > pend.until) r = 429; else if (!same(ca, pend.expect, 32)) r = 403; else if (count >= PHONES) r = 409;
    else { entry_t *p = &ph[count++]; memset(p, 0, sizeof *p); uint8_t i[4]; plat_random(i, 4); hex(i, 4, p->p.id); strcpy(pid, p->p.id); strcpy(p->p.name, "Phone"); memcpy(p->key, pend.key, 32); store(); code[0] = 0; tries = 0; }  // each code pairs one phone
    pend.on = false; mbedtls_platform_zeroize(pend.key, 32); pthread_mutex_unlock(&mx); return r;
}
int pair_list(phone_t out[PHONES]) { pthread_mutex_lock(&mx); int n = count; for (int i = 0; i < n; i++) out[i] = ph[i].p; pthread_mutex_unlock(&mx); return n; }
static int find(const char *pid) { int i = 0; while (i < count && strcmp(ph[i].p.id, pid)) i++; return i; }
bool pair_name(const char *pid, const char *name) { pthread_mutex_lock(&mx); int i = find(pid); bool ok = i < count; if (ok) { set_name(ph[i].p.name, sizeof ph[i].p.name, name); store(); } pthread_mutex_unlock(&mx); return ok; }
bool pair_remove(const char *pid) {
    pthread_mutex_lock(&mx); int i = find(pid); bool ok = i < count;
    if (ok) { for (int k = 0; k < SESSIONS; k++) if (ses[k].used && !strcmp(ses[k].phone, ph[i].p.id)) memset(&ses[k], 0, sizeof ses[k]); memmove(ph + i, ph + i + 1, (size_t)(count - i - 1) * sizeof *ph); count--; memset(&ph[count], 0, sizeof *ph); store(); }
    pthread_mutex_unlock(&mx); return ok;
}

// ---- sealed requests ----
bool secure_open(const char *pid, char sid[33]) {
    pthread_mutex_lock(&mx); int i = pid ? find(pid) : count; if (i >= count) { pthread_mutex_unlock(&mx); return false; }
    int k = 0; for (int j = 1; j < SESSIONS; j++) {  // a free place, else the oldest that never proved its key, else the oldest
        const session_t *a = &ses[j], *b = &ses[k]; int ra = !a->used ? 0 : !a->proven ? 1 : 2, rb = !b->used ? 0 : !b->proven ? 1 : 2; if (ra < rb || (ra == rb && a->last < b->last)) k = j;
    }
    session_t *s = &ses[k]; memset(s, 0, sizeof *s); s->used = true; s->last = plat_up_ms(); strcpy(s->phone, pid); plat_random(s->sid, 16); clock_hmac(ph[i].key, 32, "session", 7, s->sid, 16, s->key); hex(s->sid, 16, sid);
    pthread_mutex_unlock(&mx); return true;
}
static bool fresh(session_t *s, uint64_t n) {  // each number once, a little out of order is fine
    if (!n) return false;
    if (n > s->top) { uint64_t d = n - s->top; s->seen = d > 63 ? 1 : s->seen << d | 1; s->top = n; return true; }
    uint64_t d = s->top - n; if (d > 63 || (s->seen >> d & 1)) return false;
    s->seen |= 1ull << d; return true;
}
static bool seal(bool enc, const uint8_t key[32], uint8_t dir, const uint8_t num[8], const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[16]) {
    uint8_t iv[12] = { dir }; memcpy(iv + 4, num, 8); mbedtls_gcm_context g; mbedtls_gcm_init(&g); bool ok = !mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256);
    if (ok) ok = enc ? !mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, n, iv, 12, (const uint8_t *)"AZ1", 3, in, out, 16, tag) : !mbedtls_gcm_auth_decrypt(&g, n, iv, 12, (const uint8_t *)"AZ1", 3, tag, 16, in, out);
    mbedtls_gcm_free(&g); return ok;
}
char *secure_call(const char *text, secure_fn_t fn, int *status) {
    size_t tn = text ? strlen(text) : 0, n = 0; uint8_t *raw = malloc(tn / 4 * 3 + 4), *plain = NULL; char *out = NULL; *status = 400; char me[9]; uint8_t key[32], num[8];
    if (!raw || mbedtls_base64_decode(raw, tn / 4 * 3 + 3, &n, (const uint8_t *)text, tn) || n < 16 + 8 + 2 + 16) goto out;
    memcpy(num, raw + 16, 8); size_t bn = n - 40; if (!(plain = calloc(1, bn + 1))) goto out;
    *status = 409; pthread_mutex_lock(&mx); session_t *s = NULL; for (int i = 0; i < SESSIONS; i++) if (ses[i].used && same(ses[i].sid, raw, 16)) s = &ses[i];
    uint64_t ctr = 0; for (int i = 0; i < 8; i++) ctr = ctr << 8 | num[i];
    bool ok = s && seal(false, s->key, 1, num, raw + 24, bn, plain, raw + 24 + bn) && fresh(s, ctr); if (ok) { s->proven = true; s->last = plat_up_ms(); memcpy(key, s->key, 32); strcpy(me, s->phone); }
    pthread_mutex_unlock(&mx); if (!ok) goto out;
    int st = 400; char *a = NULL; cJSON *o = cJSON_Parse((char *)plain); const char *p = cJSON_GetStringValue(cJSON_GetObjectItem(o, "p")); cJSON *b = cJSON_GetObjectItem(o, "b"); if (p) { char *bt = b ? cJSON_PrintUnformatted(b) : NULL; a = fn(p, bt, me, &st); free(bt); } cJSON_Delete(o);
    size_t an = a ? strlen(a) : 2, on = an + 24; char *j = malloc(on); if (j) { int k = snprintf(j, on, "{\"s\":%d,\"b\":%s}", st, a ? a : "{}"); uint8_t *c = malloc((size_t)k + 16); size_t bl = ((size_t)k + 16 + 2) / 3 * 4 + 1; out = malloc(bl + 2);
        if (c && out && seal(true, key, 2, num, (uint8_t *)j, (size_t)k, c, c + k) && !mbedtls_base64_encode((uint8_t *)out + 1, bl, &n, c, (size_t)k + 16)) { out[0] = '"'; strcpy(out + 1 + n, "\""); *status = 200; }
        else { free(out); out = NULL; *status = 500; }
        free(c); mbedtls_platform_zeroize(j, on); }
    free(a); free(j);
out:
    mbedtls_platform_zeroize(key, 32); free(plain); free(raw); return out;
}

// ---- passes for sending one file ----
void ticket_make(const char *uri, long size, char out[33]) {
    uint8_t r[16]; plat_random(r, 16); hex(r, 16, out); pthread_mutex_lock(&mx); int k = 0; for (int i = 1; i < 4; i++) if (tick[i].until < tick[k].until) k = i;
    snprintf(tick[k].uri, sizeof tick[k].uri, "%s", uri); strcpy(tick[k].secret, out); tick[k].size = size; tick[k].until = plat_up_ms() + 30000; pthread_mutex_unlock(&mx);
}
bool ticket_take(const char *secret, const char *uri, long size) {
    if (!secret || strlen(secret) != 32) return false;
    bool ok = false; pthread_mutex_lock(&mx); for (int i = 0; i < 4; i++) if (tick[i].until > plat_up_ms() && same(tick[i].secret, secret, 32)) { ok = !strcmp(tick[i].uri, uri) && tick[i].size == size; memset(&tick[i], 0, sizeof tick[i]); }
    pthread_mutex_unlock(&mx); return ok;
}
