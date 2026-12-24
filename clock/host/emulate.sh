#!/bin/bash
# Boots the clock's real software in Espressif's chip emulator. The phone page is then at http://localhost:8081
# KEEP=1 starts again with the same flash contents
B=${BUILD:?folder of the emulator build}; Q=${QEMU:-qemu-system-xtensa}; F=${FLASH:-/tmp/clock_flash.bin}
cd "$B" && { [ -n "$KEEP" ] || python -m esptool --chip esp32s3 merge_bin --fill-flash-size 16MB -o "$F" @flash_args > /dev/null; } && exec timeout "${SECS:-60}" "$Q" -M esp32s3 -m 8M -nographic -global driver=ssi_psram,property=is_octal,value=true -drive file="$F",if=mtd,format=raw -nic user,model=open_eth,hostfwd=tcp:127.0.0.1:8081-:80 -serial mon:stdio
