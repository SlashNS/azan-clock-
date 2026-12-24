-include local.mk
ifeq ($(IDF_PATH),)
$(error Set IDF_PATH to an ESP-IDF 5.5 folder, or write it in local.mk)
endif
# Runs the clock's shared code on a PC:  make run   (then open http://localhost:8080)
CJSON ?= $(IDF_PATH)/components/json/cJSON
C = ../components/core
CORE = $(C)/app.c $(C)/api.c $(C)/settings.c $(C)/prayer.c $(C)/library.c $(C)/player.c $(C)/mp3.c $(C)/catalog.c $(C)/secure.c $(C)/update.c $(CJSON)/cJSON.c
all: server
# the same encryption library the clock uses, from ESP-IDF
MBED ?= $(IDF_PATH)/components/mbedtls/mbedtls
MBINC = -I$(MBED)/include -I$(CURDIR) -DMBEDTLS_CONFIG_FILE='"mbed_config.h"'
MBSRC = aes base64 bignum bignum_core block_cipher cipher cipher_wrap constant_time ecdsa ecp ecp_curves gcm md platform platform_util sha256 asn1write asn1parse
libmbed.a: $(MBSRC:%=$(MBED)/library/%.c)
	mkdir -p mbobj && cd mbobj && $(CC) -O2 -w $(MBINC) -c $^ && $(AR) rcs ../$@ *.o
, := ,
FLAGS = $(FLAGS_EXTRA) -O2 -g -Wall -Wextra -Wno-unused-parameter -D_GNU_SOURCE -DAZAN_TEST_KEY -fsanitize=address,undefined -ftrivial-auto-var-init=pattern -I$(C) -I$(CJSON) $(MBINC) -I.
server: server.c pc_plat.c libmbed.a $(CORE) $(C)/*.h
	$(CC) $(FLAGS) -o $@ server.c pc_plat.c $(CORE) libmbed.a -lm -lpthread -lz
unit: unit.c pc_plat.c libmbed.a $(CORE) $(C)/*.h
	$(CC) $(FLAGS) -o $@ unit.c pc_plat.c $(CORE) libmbed.a -lm -lpthread -lz
prayer_cli: test/prayer_cli.c $(C)/prayer.c $(C)/prayer.h
	$(CC) $(FLAGS) -o $@ test/prayer_cli.c $(C)/prayer.c -lm
sched_test: test/sched_test.c $(C)/app.c $(C)/settings.c $(C)/prayer.c $(C)/*.h
	$(CC) -O2 $(filter-out -fsanitize=address$(,)undefined,$(FLAGS)) -o $@ test/sched_test.c $(C)/app.c $(C)/settings.c $(C)/prayer.c $(CJSON)/cJSON.c -lm -lpthread
run: server
	./server
U = ../components/ui
LVGL ?= ../components/lvgl
LVSRC = $(shell find -L $(LVGL)/src -name '*.c' | grep -v -E '/(vg_lite|nxp|renesas|sdl|dma2d|thorvg|drivers)/')
liblv.a: $(U)/lv_conf.h
	mkdir -p lvobj && echo "$(LVSRC)" | tr ' ' '\n' | xargs -P 4 -I{} sh -c 'o=lvobj/x$$(echo {} | tr / _).o; $(CC) -O2 -w -DLV_CONF_INCLUDE_SIMPLE -I$(U) -I$(LVGL) -c {} -o $$o' && rm -f $@ && $(AR) rcs $@ lvobj/*.o
screens: screens.c pc_plat.c liblv.a libmbed.a $(CORE) $(U)/ui.c $(wildcard $(U)/fonts/*.c) $(U)/assets/ui_assets.c $(U)/ui.h
	$(CC) $(FLAGS) -DLV_CONF_INCLUDE_SIMPLE -DASSET_DIR='"$(abspath $(U)/assets)"' -I$(U) -I$(LVGL) -o $@ screens.c pc_plat.c $(CORE) $(U)/ui.c $(U)/fonts/*.c $(U)/assets/ui_assets.c liblv.a libmbed.a -lm -lpthread -lz
