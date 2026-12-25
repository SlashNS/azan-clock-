// Wi-Fi, the setup hotspot, internet time, the phone page and downloads
#include "net.h"
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/time.h>
#include "app.h"
#include "board.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif_sntp.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mdns.h"
#include "nvs.h"
#include "plat.h"
#include "secure.h"

static const char *TAG = "net";
volatile bool time_trusted;
static esp_netif_t *sta_if, *ap_if; static char ssid[33], pass[65], ap_name[33], ap_pass[16], sta_ip[16], host[40];
static volatile bool up, ap_on, wifi_ok; static int64_t down_since, join_at, ap_off_at;

static void nvs_text(const char *key, char *buf, size_t n, bool write) {
    nvs_handle_t h; if (nvs_open("net", write ? NVS_READWRITE : NVS_READONLY, &h) != ESP_OK) return;
    if (write) { nvs_set_str(h, key, buf); nvs_commit(h); } else if (nvs_get_str(h, key, buf, &n) != ESP_OK) buf[0] = 0;
    nvs_close(h);
}

// ---- Wi-Fi ----
static void ap_start(void) {
    if (ap_on || !wifi_ok) return;
    wifi_config_t c = { .ap = { .max_connection = 4, .channel = 1, .authmode = WIFI_AUTH_WPA2_PSK } }; strlcpy((char *)c.ap.ssid, ap_name, sizeof c.ap.ssid); strlcpy((char *)c.ap.password, ap_pass, sizeof c.ap.password); c.ap.ssid_len = strlen(ap_name);
    ap_on = true; esp_wifi_set_mode(WIFI_MODE_APSTA); esp_wifi_set_config(WIFI_IF_AP, &c); ESP_LOGI(TAG, "hotspot %s", ap_name);
}
static void ap_stop(void) { if (ap_on) { ap_on = false; esp_wifi_set_mode(WIFI_MODE_STA); } }
static void sta_connect(void) {
    if (!*ssid || !wifi_ok) return;
    wifi_config_t c = { .sta = { .threshold.authmode = *pass ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN, .sae_pwe_h2e = WPA3_SAE_PWE_BOTH, .scan_method = WIFI_ALL_CHANNEL_SCAN, .sort_method = WIFI_CONNECT_AP_BY_SIGNAL } }; memcpy(c.sta.ssid, ssid, MIN(strlen(ssid), sizeof c.sta.ssid)); strlcpy((char *)c.sta.password, pass, sizeof c.sta.password);
    esp_wifi_set_config(WIFI_IF_STA, &c); esp_wifi_connect();
}
static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) { if (up || !down_since) down_since = esp_timer_get_time(); up = false; sta_ip[0] = 0; }
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = data; esp_ip4addr_ntoa(&e->ip_info.ip, sta_ip, sizeof sta_ip); up = true; down_since = 0; ESP_LOGI(TAG, "connected, %s", sta_ip);
        if (ap_on) ap_off_at = esp_timer_get_time() + 120 * 1000000LL;  // leave the phone time to read the new address
    }
}
__attribute__((unused)) static void synced(struct timeval *tv) { time_trusted = true; board_rtc_set(tv->tv_sec); app_settings_changed(false); ESP_LOGI(TAG, "time set from the internet"); }
void plat_wifi_get(plat_wifi_t *w) {
    memset(w, 0, sizeof *w); snprintf(w->host, sizeof w->host, "%s.local", host); bool setup = ap_on && !up; w->mode = setup ? 3 : up ? 2 : *ssid ? 1 : 0;
    strlcpy(w->ssid, setup ? ap_name : ssid, sizeof w->ssid); strlcpy(w->ip, setup ? "192.168.4.1" : sta_ip, sizeof w->ip); strlcpy(w->pass, ap_pass, sizeof w->pass);
    if (up && wifi_ok) { static int64_t t; static int r; if (esp_timer_get_time() - t > 10000000) { t = esp_timer_get_time(); esp_wifi_sta_get_rssi(&r); } w->rssi = r; }
}
char *plat_wifi_json(void) {
    static const char *const M[] = { "off", "joining", "sta", "ap" }; plat_wifi_t w; plat_wifi_get(&w); cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "mode", M[w.mode]); cJSON_AddStringToObject(o, "ssid", w.ssid); cJSON_AddStringToObject(o, "ip", w.ip); cJSON_AddNumberToObject(o, "rssi", w.rssi); cJSON_AddStringToObject(o, "host", w.host); char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); return t;
}
char *plat_wifi_scan(void) {
    cJSON *a = cJSON_CreateArray(); uint16_t n = 0; wifi_scan_config_t c = { .scan_time.active = { .min = 60, .max = 120 } };
    if (wifi_ok && !up) esp_wifi_disconnect();  // a radio that is busy joining can't look around
    if (wifi_ok && esp_wifi_scan_start(&c, true) == ESP_OK) {
        esp_wifi_scan_get_ap_num(&n); if (n > 30) n = 30;
        wifi_ap_record_t *r = calloc(n ? n : 1, sizeof *r); if (r) esp_wifi_scan_get_ap_records(&n, r); else n = 0;
        for (int i = 0; i < n; i++) {
            const char *s = (const char *)r[i].ssid; bool seen = !*s; for (int k = 0; k < i && !seen; k++) seen = !strcmp(s, (const char *)r[k].ssid);
            if (seen) continue;
            cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "ssid", s); cJSON_AddNumberToObject(o, "rssi", r[i].rssi); cJSON_AddBoolToObject(o, "lock", r[i].authmode != WIFI_AUTH_OPEN); cJSON_AddItemToArray(a, o);
        }
        free(r);
    }
    char *t = cJSON_PrintUnformatted(a); cJSON_Delete(a); return t;
}
void plat_wifi_join(const char *s, const char *p) { strlcpy(ssid, s, sizeof ssid); strlcpy(pass, p, sizeof pass); nvs_text("ssid", ssid, 0, true); nvs_text("pass", pass, 0, true); join_at = esp_timer_get_time() + 800000; }
void plat_hotspot(void) {
    if (!wifi_ok) return;
    up = false; ap_off_at = 0; down_since = esp_timer_get_time(); esp_wifi_disconnect(); ap_start(); }

// ---- names for the captive page: every address leads to the clock ----
static void dns_task(void *arg) {
    int s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY) }; bind(s, (void *)&a, sizeof a); uint8_t b[300];
    for (;;) {
        struct sockaddr_in f; socklen_t fl = sizeof f; int n = recvfrom(s, b, 256, 0, (void *)&f, &fl); if (n < 17 || !ap_on || b[2] & 0x80) { if (n < 0) vTaskDelay(100); continue; }
        int q = 12; while (q < n && b[q]) q += b[q] + 1;
        q += 5; if (q > n) continue;
        bool v4 = b[q - 3] == 1; b[2] = 0x84 | (b[2] & 1); b[3] = 0; b[6] = 0; b[7] = v4; memset(b + 8, 0, 4); n = q;  // one A record, or an empty answer
        if (v4) { static const uint8_t R[] = { 0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1 }; memcpy(b + q, R, sizeof R); n += sizeof R; }
        sendto(s, b, n, 0, (void *)&f, fl);
    }
}

// ---- web server ----
extern const uint8_t page_start[] asm("_binary_index_html_gz_start"), page_end[] asm("_binary_index_html_gz_end"), cities_start[] asm("_binary_cities_json_gz_start"), cities_end[] asm("_binary_cities_json_gz_end");
static esp_err_t send_json(httpd_req_t *r, int status, const char *t) { httpd_resp_set_status(r, status == 200 ? "200 OK" : status == 401 ? "401 Unauthorized" : status == 429 ? "429 Too Many Requests" : status == 403 ? "403 Forbidden" : status == 404 ? "404 Not Found" : status == 409 ? "409 Conflict" : "400 Bad Request"); httpd_resp_set_type(r, "application/json"); httpd_resp_set_hdr(r, "Cache-Control", "no-store"); return httpd_resp_sendstr(r, t); }
static esp_err_t send_error(httpd_req_t *r, int status, const char *msg) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "error", msg); char *t = cJSON_PrintUnformatted(o); cJSON_Delete(o); esp_err_t e = send_json(r, status, t ? t : "{}"); free(t); return e; }
static void guard(httpd_req_t *r) {  // the page may talk only to this clock and the city search, and no other site may frame it
    httpd_resp_set_hdr(r, "Content-Security-Policy", "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; img-src data:; connect-src 'self' https://geocoding-api.open-meteo.com; frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
    httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff"); httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
}
static esp_err_t send_gz(httpd_req_t *r, const char *type, const uint8_t *a, const uint8_t *b) {
    guard(r); httpd_resp_set_type(r, type); httpd_resp_set_hdr(r, "Content-Encoding", "gzip"); httpd_resp_set_hdr(r, "Cache-Control", "no-cache"); return httpd_resp_send(r, (const char *)a, b - a); }
static esp_err_t on_get(httpd_req_t *r) {
    char path[64]; strlcpy(path, r->uri, sizeof path); char *q = strchr(path, '?'); if (q) *q = 0;
    if (!strcmp(path, "/")) return send_gz(r, "text/html; charset=utf-8", page_start, page_end);
    if (!strcmp(path, "/cities.json")) return send_gz(r, "application/json", cities_start, cities_end);
#ifdef CONFIG_AZAN_EMULATOR
    if (!strncmp(path, "/show/", 6)) { extern char emulator_page[]; strlcpy(emulator_page, path + 6, 16); return httpd_resp_sendstr(r, "ok"); }
    if (!strcmp(path, "/code")) { char c[7]; pair_show(c); return httpd_resp_sendstr(r, c); }
    if (!strcmp(path, "/picture")) { extern const void *board_picture(void); return httpd_resp_send(r, board_picture(), 800 * 480 * 2); }
    if (!strcmp(path, "/tasks")) { char *b = heap_caps_malloc(4096, MALLOC_CAP_SPIRAM); TaskStatus_t *t = malloc(40 * sizeof *t); int n = uxTaskGetSystemState(t, 40, NULL), o = 0; for (int i = 0; i < n; i++) o += snprintf(b + o, 4096 - o, "%s %u\n", t[i].pcTaskName, (unsigned)t[i].usStackHighWaterMark); esp_err_t e = httpd_resp_send(r, b, o); free(b); free(t); return e; }
#endif
    if (!strncmp(path, "/api/", 5)) { int st; char *t = api_handle("GET", path, NULL, &st); esp_err_t e = send_json(r, st, t ? t : "{}"); free(t); return e; }
    if (ap_on) { httpd_resp_set_status(r, "302 Found"); httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/"); return httpd_resp_send(r, NULL, 0); }  // phones check for a sign-in page this way
    return httpd_resp_send_404(r);
}
static int recv_some(httpd_req_t *r, char *b, int n) { for (int tries = 0; tries < 4; tries++) { int k = httpd_req_recv(r, b, n); if (k != HTTPD_SOCK_ERR_TIMEOUT) return k; } return -1; }

// the spare copy of the software
static const esp_partition_t *spare; static esp_ota_handle_t ota;
bool plat_flash_begin(size_t n) { spare = esp_ota_get_next_update_partition(NULL); return spare && n <= spare->size && esp_ota_begin(spare, OTA_WITH_SEQUENTIAL_WRITES, &ota) == ESP_OK; }
bool plat_flash_write(const void *d, size_t n) { return esp_ota_write(ota, d, n) == ESP_OK; }
bool plat_flash_end(bool keep) { if (!keep) { esp_ota_abort(ota); return true; } return esp_ota_end(ota) == ESP_OK && esp_ota_set_boot_partition(spare) == ESP_OK; }
void plat_restart(void) { esp_restart(); }
static void take_update(httpd_req_t *r, char *b) {
    update_in_t *u = calloc(1, sizeof *u); char err[112] = "The clock is too busy. Try again."; int left = r->content_len, k = 1; bool on = u && update_take_begin(u, err, sizeof err), good = on;
    while (left > 0 && (k = recv_some(r, b, MIN(left, 8192))) > 0) { left -= k; if (good) good = update_take(u, b, k); }  // after a refusal, read the rest so the phone sees the reason
    if (!on) send_error(r, 409, err); else if (update_take_end(u, !left)) send_json(r, 200, "{\"ok\":true}"); else send_error(r, 400, u->bad);
    free(u);
}
static void take_recording(httpd_req_t *r, char *b) {
    char tmp[200], err[128] = "", title[TITLE_LEN], f[4]; const char *q = strchr(r->uri, '?'); q = q ? q + 1 : ""; query_get(q, "title", title, sizeof title); query_get(q, "fajr", f, sizeof f);
    if (!lib_upload_begin(tmp, sizeof tmp, r->content_len, err, sizeof err)) { int left = r->content_len, k; while (left > 0 && (k = recv_some(r, b, MIN(left, 8192))) > 0) left -= k; send_error(r, 409, err); return; }
    FILE *o = fopen(tmp, "wb"); int left = r->content_len; bool ok = o != NULL; while (ok && left > 0) { int k = recv_some(r, b, MIN(left, 8192)); if (k <= 0 || (int)fwrite(b, 1, k, o) != k) ok = false; else left -= k; }
    if (o && fclose(o)) ok = false;
    if (lib_upload_end(tmp, *title ? title : "My azan", *f == '1', ok)) send_json(r, 200, "{\"ok\":true}"); else send_error(r, 400, "The upload didn't finish.");
}
static void big_post(void *arg) {  // long uploads get their own task, so the page keeps updating
    httpd_req_t *r = arg; char *b = heap_caps_malloc(8192, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); if (!b) send_error(r, 400, "The clock is too busy. Try again."); else if (!strcmp(r->uri, "/api/update")) take_update(r, b); else take_recording(r, b);
    free(b); httpd_req_async_handler_complete(r); vTaskDelete(NULL);
}
static esp_err_t on_post(httpd_req_t *r) {
    bool update = !strcmp(r->uri, "/api/update");
    if (update || !strncmp(r->uri, "/api/library/upload", 19)) { char tk[40] = ""; httpd_req_get_hdr_value_str(r, "X-Ticket", tk, sizeof tk); if (!ticket_take(tk, r->uri, r->content_len)) return send_error(r, 401, "Pair this phone with the clock first."); httpd_req_t *c; if (httpd_req_async_handler_begin(r, &c) != ESP_OK) return send_error(r, 400, "The clock is too busy. Try again."); if (xTaskCreatePinnedToCore(big_post, "upload", 8192, c, 4, NULL, 0) != pdPASS) { send_error(c, 400, "The clock is too busy. Try again."); httpd_req_async_handler_complete(c); } return ESP_OK; }
    if (r->content_len > 16000) return send_error(r, 400, "That was too much at once.");
    char *b = calloc(1, r->content_len + 1); int got = 0; while (b && got < r->content_len) { int k = recv_some(r, b + got, r->content_len - got); if (k <= 0) { free(b); return ESP_FAIL; } got += k; }
    int st; char *t = api_handle("POST", r->uri, b, &st); free(b); esp_err_t e = send_json(r, st, t ? t : "{}"); free(t); return e;
}
static void web_start(void) {
    httpd_config_t c = HTTPD_DEFAULT_CONFIG(); c.stack_size = 10240; c.lru_purge_enable = true; c.uri_match_fn = httpd_uri_match_wildcard; c.max_open_sockets = 7; c.recv_wait_timeout = 10; c.core_id = 0; httpd_handle_t h = NULL; if (httpd_start(&h, &c) != ESP_OK) { ESP_LOGE(TAG, "web page failed to start"); return; }
    static const httpd_uri_t G = { .uri = "/*", .method = HTTP_GET, .handler = on_get }, P = { .uri = "/api/*", .method = HTTP_POST, .handler = on_post }; httpd_register_uri_handler(h, &G); httpd_register_uri_handler(h, &P);
}

// ---- downloads ----
bool plat_download(const char *url, plat_sink_t sink, void *ctx, char *err, size_t n) {
    if (!up) { snprintf(err, n, "The clock isn't on Wi-Fi yet."); return false; }
    esp_http_client_config_t c = { .url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 15000, .buffer_size = 4096, .buffer_size_tx = 4096, .user_agent = "Mozilla/5.0 (azan clock " CLOCK_VERSION ")", .keep_alive_enable = true };
    esp_http_client_handle_t h = esp_http_client_init(&c); if (!h) { snprintf(err, n, "That link isn't valid."); return false; }
    int status = 0; int64_t total = -1; bool ok = false;
    for (int hop = 0; hop < 6; hop++) {
        if (esp_http_client_open(h, 0) != ESP_OK) { snprintf(err, n, "The clock couldn't reach that website."); break; }
        total = esp_http_client_fetch_headers(h); status = esp_http_client_get_status_code(h);
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) { if (esp_http_client_set_redirection(h) != ESP_OK) break; esp_http_client_close(h); continue; }
        ok = status == 200; if (!ok) snprintf(err, n, status == 404 ? "That recording isn't there any more (404)." : "The website answered with error %d.", status);
        break;
    }
    char *b = ok ? heap_caps_malloc(4096, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : NULL; int64_t got = 0;
    while (ok && b) { int k = esp_http_client_read(h, b, 4096); if (k < 0) { ok = false; break; } if (!k) { ok = esp_http_client_is_complete_data_received(h); break; } got += k; if (!sink(ctx, b, k, total > 0 ? total : -1)) { ok = false; break; } }
    if (!ok && !*err) snprintf(err, n, "The download was cut off. Try again.");
    free(b); esp_http_client_cleanup(h); return ok && got > 0;
}

static void net_task(void *arg) {
    int64_t last_try = 0; for (;;) {
        vTaskDelay(pdMS_TO_TICKS(300)); int64_t now = esp_timer_get_time();
        if (join_at && now > join_at) { join_at = 0; esp_wifi_disconnect(); vTaskDelay(pdMS_TO_TICKS(200)); down_since = now; last_try = now; sta_connect(); continue; }
        if (up) { if (ap_on && ap_off_at && now > ap_off_at) ap_stop(); continue; }
        if (!*ssid) { ap_start(); continue; }
        if (down_since && now - down_since > 90 * 1000000LL && !time_trusted) ap_start();  // can't get on the home Wi-Fi: offer setup again
        if (now - last_try > (ap_on ? 45 : 12) * 1000000LL) { last_try = now; sta_connect(); }
    }
}
#ifdef CONFIG_AZAN_EMULATOR
// The emulator has a plain network card instead of Wi-Fi
#include "esp_eth.h"
static void eth_ip(void *a, esp_event_base_t b, int32_t id, void *d) { ip_event_got_ip_t *e = d; esp_ip4addr_ntoa(&e->ip_info.ip, sta_ip, sizeof sta_ip); up = true; ESP_LOGI(TAG, "emulator network, %s", sta_ip); }
static void emulator_network(void) {
    esp_netif_config_t nc = ESP_NETIF_DEFAULT_ETH(); esp_netif_t *n = esp_netif_new(&nc); eth_mac_config_t mc = ETH_MAC_DEFAULT_CONFIG(); eth_phy_config_t pc = ETH_PHY_DEFAULT_CONFIG(); pc.autonego_timeout_ms = 100; esp_eth_config_t ec = ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&mc), esp_eth_phy_new_dp83848(&pc)); esp_eth_handle_t h = NULL;
    strcpy(ssid, "Emulator"); if (esp_eth_driver_install(&ec, &h) == ESP_OK) { esp_netif_attach(n, esp_eth_new_netif_glue(h)); esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, eth_ip, NULL); esp_eth_start(h); }
}
#endif
void net_start(void) {
    app_lock(); strlcpy(host, S.host, sizeof host); app_unlock(); nvs_text("ssid", ssid, sizeof ssid, false); nvs_text("pass", pass, sizeof pass, false); nvs_text("appass", ap_pass, sizeof ap_pass, false);
    if (strlen(ap_pass) < 8) { static const char C[] = "abcdefghjkmnpqrstuvwxyz23456789"; for (int i = 0; i < 8; i++) ap_pass[i] = C[esp_random() % (sizeof C - 1)]; ap_pass[8] = 0; nvs_text("appass", ap_pass, 0, true); }
    uint8_t mac[6]; esp_read_mac(mac, ESP_MAC_WIFI_STA); snprintf(ap_name, sizeof ap_name, "Azan-Clock-%02X%02X", mac[4], mac[5]);
    ESP_ERROR_CHECK(esp_netif_init()); ESP_ERROR_CHECK(esp_event_loop_create_default()); sta_if = esp_netif_create_default_wifi_sta(); ap_if = esp_netif_create_default_wifi_ap(); esp_netif_set_hostname(sta_if, host);
#ifdef CONFIG_AZAN_EMULATOR
    emulator_network();
#else
    wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT(); wifi_ok = esp_wifi_init(&c) == ESP_OK;
#endif
    if (wifi_ok) {
        esp_wifi_set_storage(WIFI_STORAGE_RAM); esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL); esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL); esp_wifi_set_mode(WIFI_MODE_STA); esp_wifi_start(); esp_wifi_set_ps(WIFI_PS_MIN_MODEM); if (*ssid) { down_since = esp_timer_get_time(); sta_connect(); }
        xTaskCreatePinnedToCore(net_task, "net", 5120, NULL, 4, NULL, 0); xTaskCreatePinnedToCore(dns_task, "names", 3072, NULL, 3, NULL, 0);
    } else ESP_LOGW(TAG, "no Wi-Fi radio");
#ifndef CONFIG_AZAN_EMULATOR  // the emulator tests set the time themselves, so they don't depend on the time of day
    esp_sntp_config_t s = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(3, ESP_SNTP_SERVER_LIST("pool.ntp.org", "time.google.com", "time.cloudflare.com")); s.sync_cb = synced; s.renew_servers_after_new_IP = false; esp_netif_sntp_init(&s);
#endif
    if (mdns_init() == ESP_OK) { mdns_hostname_set(host); mdns_instance_name_set("Azan clock"); mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0); }
    web_start();
}
