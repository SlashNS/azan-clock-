// New software for the clock. The app sends it, and the clock installs only files signed with the maker's private key. The matching public key is in update_key.h.
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/sha256.h"
#include "plat.h"
#if defined(AZAN_TEST_KEY) || defined(CONFIG_AZAN_EMULATOR)
#include "../../host/test/test_key.h"  // PC and emulator tests only, never on a real clock
#else
#include "update_key.h"
#endif

static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; static update_t st;
static void set(int pct, const char *msg) { pthread_mutex_lock(&mx); st.pct = pct; if (msg) snprintf(st.msg, sizeof st.msg, "%s", msg); pthread_mutex_unlock(&mx); }
static void finish(bool ok, const char *msg) { pthread_mutex_lock(&mx); st.busy = false; st.ok = ok; st.pct = 0; snprintf(st.msg, sizeof st.msg, "%s", msg); pthread_mutex_unlock(&mx); }
static uint32_t number(const char *v) { unsigned a = 0, b = 0, c = 0; return sscanf(v, "%u.%u.%u", &a, &b, &c) >= 2 && a < 256 && b < 256 && c < 256 ? a << 16 | b << 8 | c : 0; }
update_t update_status(void) { pthread_mutex_lock(&mx); update_t s = st; pthread_mutex_unlock(&mx); return s; }

static bool signed_by_us(const uint8_t hash[32], const uint8_t sig[64]) {  // ECDSA on P-256
    mbedtls_ecp_group g; mbedtls_ecp_point q; mbedtls_mpi r, s; mbedtls_ecp_group_init(&g); mbedtls_ecp_point_init(&q); mbedtls_mpi_init(&r); mbedtls_mpi_init(&s);
    bool ok = !mbedtls_ecp_group_load(&g, MBEDTLS_ECP_DP_SECP256R1) && !mbedtls_ecp_point_read_binary(&g, &q, UPDATE_KEY, 65) && !mbedtls_ecp_check_pubkey(&g, &q) && !mbedtls_mpi_read_binary(&r, sig, 32) && !mbedtls_mpi_read_binary(&s, sig + 32, 32) && !mbedtls_ecdsa_verify(&g, hash, 32, &q, &r, &s);
    mbedtls_mpi_free(&s); mbedtls_mpi_free(&r); mbedtls_ecp_point_free(&q); mbedtls_ecp_group_free(&g); return ok;
}
static uint32_t le(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static bool open_file(update_in_t *u) {
    uint8_t h[32]; uint32_t v = le(u->head + 12); u->size = le(u->head + 8); u->bad = "That file isn't an update for this clock.";
    if (memcmp(u->head, "AZANUPD1", 8) || u->size < 100000 || u->size > 0x300000) return false;
    mbedtls_sha256(u->head, 48, h, 0); if (!signed_by_us(h, u->head + 48)) { u->bad = "That update isn't signed by the clock's maker, so it wasn't installed."; return false; }
    if (v < number(CLOCK_VERSION)) { u->bad = "That update is older than what the clock already has."; return false; }
    snprintf(u->ver, sizeof u->ver, "%u.%u.%u", (unsigned)(v >> 16 & 255), (unsigned)(v >> 8 & 255), (unsigned)(v & 255));
    u->bad = "The clock couldn't store the update."; mbedtls_sha256_context *c = malloc(sizeof *c); if (!c) return false;
    mbedtls_sha256_init(c); mbedtls_sha256_starts(c, 0); u->sha = c; if (!plat_flash_begin(u->size)) return false;
    u->bad = NULL; u->open = true; return true;
}
bool update_take(update_in_t *u, const void *data, size_t n) {
    const uint8_t *d = data; if (u->bad) return false;
    if (u->got < UPDATE_HEAD) { size_t k = UPDATE_HEAD - u->got; if (k > n) k = n; memcpy(u->head + u->got, d, k); u->got += k; d += k; n -= k; if (u->got < UPDATE_HEAD) return true; if (!open_file(u)) return false; }
    if (!n) return true;
    if (u->got - UPDATE_HEAD + n > u->size) { u->bad = "The update file is damaged. Download it again."; return false; }
    mbedtls_sha256_update(u->sha, d, n); if (!plat_flash_write(d, n)) { u->bad = "The clock couldn't store the update."; return false; }
    u->got += n; int pct = (int)((u->got - UPDATE_HEAD) * 99 / u->size); if (pct != st.pct) set(pct, NULL);
    return true;
}
static void *restart(void *a) {  // never in the middle of an azan or just before one
    (void)a; for (int i = 0; i < 1800; i++) { plat_sleep_ms(i ? 1000 : 2000); status_t s = app_status(); time_t now = plat_now(); if (s.state == S_IDLE && !(s.have_times && s.next_at > now && s.next_at - now < 60)) break; }
    plat_restart(); return NULL;
}
static void restart_run(void *a) { restart(a); }
static bool take_end(update_in_t *u, bool complete) {
    uint8_t h[32]; bool ok = u->open && complete && !u->bad && u->got == u->size + UPDATE_HEAD; if (!ok && !u->bad) u->bad = "The update was cut off. Try again.";
    if (u->sha) { mbedtls_sha256_finish(u->sha, h); mbedtls_sha256_free(u->sha); free(u->sha); u->sha = NULL; if (ok && memcmp(h, u->head + 16, 32)) { ok = false; u->bad = "The update file is damaged. Download it again."; } }
    if (u->open) { u->open = false; if (ok) plat_save("updtry", u->ver); if (!plat_flash_end(ok) && ok) { ok = false; plat_save("updtry", ""); u->bad = "The update file is damaged. Download it again."; } }
    if (ok) { set(100, "Installed. The clock is restarting."); plat_thread(restart_run, NULL, "restart", 3072, 2); }
    return ok;
}
static bool claim(char *err, size_t n) {
    pthread_mutex_lock(&mx); bool ok = !st.busy; if (ok) { st.busy = true; st.ok = false; st.pct = 0; st.msg[0] = 0; } pthread_mutex_unlock(&mx);
    if (!ok) snprintf(err, n, "The clock is already working on an update.");
    return ok;
}
static bool quiet(char *err, size_t n) {
    status_t s = app_status(); time_t now = plat_now(); if (s.state == S_IDLE && !(s.have_times && s.next != P_SUNRISE && s.next_at > now && s.next_at - now < 300)) return true;
    snprintf(err, n, s.state == S_IDLE ? "The next azan is only minutes away. Try again after it." : "Try again when the clock is quiet."); return false;
}
bool update_take_begin(update_in_t *u, char *err, size_t n) { memset(u, 0, sizeof *u); if (!quiet(err, n) || !claim(err, n)) return false; set(0, "Receiving the update"); return true; }
bool update_take_end(update_in_t *u, bool complete) { bool ok = take_end(u, complete); if (!ok) finish(false, u->bad); return ok; }

void update_init(void) {
    char *t = plat_load("updtry"); if (!t || !*t) { free(t); return; }
    if (number(t) == number(CLOCK_VERSION)) snprintf(st.msg, sizeof st.msg, "Updated to version %s.", t), st.ok = true; else snprintf(st.msg, sizeof st.msg, "Version %.15s didn't start, so the clock went back to %s.", t, CLOCK_VERSION);
    free(t); plat_save("updtry", "");
}
