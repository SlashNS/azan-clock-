#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "cJSON.h"
typedef char *(*secure_fn_t)(const char *path, const char *body /* NULL = just reading */, const char *phone, int *status);
void secure_init(void);
int pair_start(const char *a, char b[131], char confirm[65]);          // 200, 400 not valid, 429 no code on the screen or too many tries
int pair_finish(const char *confirm, char id[9]);                      // 200, 403 wrong code, 409 full, 429 too late
bool pair_name(const char *id, const char *name);
bool secure_open(const char *phone, char sid[33]);                     // false = not paired
char *secure_call(const char *text, secure_fn_t fn, int *status);      // 200 with a sealed answer, 409 = open a new session
void ticket_make(const char *uri, long size, char out[33]);            // lets one file of this size be sent to this address, once, soon
bool ticket_take(const char *secret, const char *uri, long size);
bool spake2_b(const char *ida, const char *idb, const uint8_t w[32], const uint8_t *fixed_y, const uint8_t pa[65], uint8_t pb[65], uint8_t ke[16], uint8_t ca[32], uint8_t cb[32]);
void clock_hmac(const uint8_t *key, size_t kn, const void *a, size_t an, const void *b, size_t bn, uint8_t out[32]);
