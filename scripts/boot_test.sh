#!/bin/sh
set -eu

ISO="${1:-build/baremetal32.iso}"
LOG="build/boot_test.log"

rm -f "$LOG"
timeout 8s qemu-system-i386 \
    -cdrom "$ISO" \
    -m 128M \
    -display none \
    -serial stdio \
    -no-reboot >"$LOG" 2>&1 || true

cat "$LOG"
grep -q '\[BOOT_OK\] BareMetal32 self-tests passed' "$LOG"
echo "QEMU headless boot test passed."
