#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "minimp3.h"
#define MP3_IN 8192
typedef struct { FILE *f; int len, off, rate, ch; long size; bool eof; mp3dec_t dec; uint8_t in[MP3_IN]; } mp3_t;
mp3_t *mp3_open(const char *path, void *(*fast_alloc)(size_t));
int mp3_frame(mp3_t *m, int16_t *pcm);   // samples per channel, 0 = the end. pcm NULL only counts them
long mp3_tell(const mp3_t *m);
void mp3_resync(mp3_t *m);
void mp3_close(mp3_t *m);
