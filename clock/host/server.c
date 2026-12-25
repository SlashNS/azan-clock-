// Runs the clock's own code on a PC with its phone page at http://localhost:8080
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app.h"
#include "pc_plat.h"
#include "plat.h"
#include "secure.h"
static void reply(int c, int code, const char *type, const char *b, long n) { char h[200]; int k = snprintf(h, sizeof h, "HTTP/1.1 %d X\r\nContent-Type: %s\r\nContent-Length: %ld\r\nConnection: close\r\n\r\n", code, type, n); if (write(c, h, k) > 0) while (n > 0) { long w = write(c, b, n); if (w <= 0) break; b += w; n -= w; } }
static void file(int c, const char *p, const char *type) { FILE *f = fopen(p, "rb"); if (!f) { reply(c, 404, "text/plain", "no", 2); return; } fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *b = malloc(n); n = fread(b, 1, n, f); fclose(f); reply(c, 200, type, b, n); free(b); }
static void *serve(void *a) {
    int c = (int)(intptr_t)a; char *h = calloc(1, 16384); int n = 0; char *e = NULL; while (!e && n < 16383) { int k = (int)read(c, h + n, 16383 - n); if (k <= 0) break; n += k; e = strstr(h, "\r\n\r\n"); }
    char m[8] = "", u[1024] = ""; if (e && sscanf(h, "%7s %1023s", m, u) == 2) {
        char *cl = strcasestr(h, "\r\ncontent-length:"); long len = cl ? atol(cl + 17) : 0; int have = n - (int)(e + 4 - h); char *q = strchr(u, '?'); if (q) *q++ = 0; bool post = !strcmp(m, "POST");
        char tk[40] = "", full[1100]; char *xt = strcasestr(h, "\r\nx-ticket:"); if (xt && sscanf(xt + 11, " %39[^\r\n]", tk) != 1) tk[0] = 0;
        snprintf(full, sizeof full, "%s%s%s", u, q ? "?" : "", q ? q : "");
        if (post && (!strcmp(u, "/api/library/upload") || !strcmp(u, "/api/update")) && !ticket_take(tk, full, len)) reply(c, 401, "application/json", "{\"error\":\"Pair this phone with the clock first.\"}", 49);
        else if (post && !strcmp(u, "/api/update")) {
            update_in_t in; char err[128] = "", b[8192]; long got = have; bool on = update_take_begin(&in, err, sizeof err), good = on && update_take(&in, e + 4, (size_t)have);
            while (got < len) { long k = read(c, b, sizeof b); if (k <= 0) break; got += k; if (good) good = update_take(&in, b, (size_t)k); }
            if (on && update_take_end(&in, got == len)) reply(c, 200, "application/json", "{\"ok\":true}", 11); else reply(c, on ? 400 : 409, "application/json", b, snprintf(b, sizeof b, "{\"error\":\"%s\"}", on ? in.bad : err));
        } else if (post && !strcmp(u, "/api/library/upload")) {
            char tmp[200], err[128] = "", t[TITLE_LEN], f[4]; query_get(q, "title", t, sizeof t); query_get(q, "fajr", f, sizeof f);
            if (!lib_upload_begin(tmp, sizeof tmp, len, err, sizeof err)) { char b[200]; reply(c, 409, "application/json", b, snprintf(b, sizeof b, "{\"error\":\"%s\"}", err)); }
            else { FILE *o = fopen(tmp, "wb"); long got = have; fwrite(e + 4, 1, have, o); char b[8192]; while (got < len) { long k = read(c, b, sizeof b); if (k <= 0) break; fwrite(b, 1, k, o); got += k; } fclose(o); lib_upload_end(tmp, *t ? t : "My azan", *f == '1', got == len); reply(c, 200, "application/json", "{\"ok\":true}", 11); }
        } else if (!strncmp(u, "/api/", 5)) { char *b = calloc(1, len + 1); memcpy(b, e + 4, have < len ? have : len); long got = have; while (got < len) { long k = read(c, b + got, len - got); if (k <= 0) break; got += k; } int st; char *r = api_handle(m, u, b, &st); reply(c, st, "application/json", r ? r : "{}", r ? (long)strlen(r) : 2); free(r); free(b); }
        else if (!strcmp(u, "/")) file(c, "../web/index.html", "text/html"); else if (!strcmp(u, "/cities.json")) file(c, "../web/cities.json", "application/json"); else reply(c, 404, "text/plain", "no", 2);
    }
    free(h); shutdown(c, SHUT_WR); char junk[256]; while (read(c, junk, sizeof junk) > 0) {} close(c); return NULL;
}
static bool show_code = true;  // as if the clock's Phone setup page were open
static void *ticks(void *a) { (void)a; for (;;) { app_tick(plat_now()); if (show_code) { static char was[7]; char c[7]; if (pair_show(c) && strcmp(c, was)) { FILE *f = fopen("/tmp/azclock-code", "w"); if (f) { fputs(c, f); fclose(f); } strcpy(was, c); } } usleep(200000); } return NULL; }
int main(int argc, char **argv) {
    signal(SIGPIPE, SIG_IGN); for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--ap")) pc_ap = true; if (!strcmp(argv[i], "--notime")) pc_time_ok = false; if (!strcmp(argv[i], "--nocode")) show_code = false; if (!strcmp(argv[i], "--at") && i + 1 < argc) pc_shift = atoll(argv[++i]) - time(NULL); }
    mkdir(pc_dir, 0755); app_init(); pthread_t t; pthread_create(&t, NULL, ticks, NULL);
    int s = socket(AF_INET, SOCK_STREAM, 0), one = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(8080), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; if (bind(s, (void *)&a, sizeof a) || listen(s, 16)) { perror("port 8080"); return 1; }
    char code[7]; pair_show(code); printf("http://localhost:8080  pairing code %s (newest in /tmp/azclock-code)\n", code); fflush(stdout); for (;;) { int c = accept(s, NULL, NULL); if (c >= 0) { pthread_create(&t, NULL, serve, (void *)(intptr_t)c); pthread_detach(t); } }
}
