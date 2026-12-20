#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=${OUT:-${HB_JOB_DIR:-}}
: "${out:?Set OUT to an approved external build directory or use hb-dev-job}"
python=${PYTHON:-python3}
mkdir -p "$out"
export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PWD"
"$python" -m unittest discover -s tests -v
ca65 -I firmware firmware/boot.s -o "$out/boot.o"
"$python" firmware/apps/basic/m6502_to_ca65.py --platform badge --output "$out/basic.s"
ca65 --cpu 6502 "$out/basic.s" -o "$out/basic.o"
ld65 -C firmware/badge.cfg "$out/boot.o" "$out/basic.o" -m "$out/hb_badge.map" -Ln "$out/hb_badge.lbl" -o "$out/hb_badge.rom"
"$python" tests/boot_smoke.py "$out/hb_badge.rom"
# Independent compiled CPU core: same ROM, separate execution path.
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -shared -fPIC native/cpu.c -o "$out/libhb_badge.so"
"$python" tests/native_boot.py "$out/hb_badge.rom" "$out/libhb_badge.so"
"$python" tests/cpu_differential.py "$out/libhb_badge.so"
"$python" tests/indexed_modes.py "$out/libhb_badge.so"
ca65 -D SERIAL_DIAG=1 -I firmware firmware/boot.s -o "$out/serial_diag.o"
ld65 -C firmware/badge.cfg "$out/serial_diag.o" -o "$out/serial_diag.rom"
"$python" tests/native_serial.py "$out/serial_diag.rom" "$out/libhb_badge.so"
"$python" tests/native_tessera.py "$out/hb_badge.rom" "$out/libhb_badge.so"
"$python" tests/native_pilot.py "$out/hb_badge.rom" "$out/libhb_badge.so"
"$python" tests/decimal.py "$out/libhb_badge.so"
"$python" tests/basic_cpu_modes.py "$out/libhb_badge.so"
"$python" tests/cpu_completion.py "$out/libhb_badge.so"
"$python" tests/native_basic.py "$out/hb_badge.rom" "$out/libhb_badge.so"
ca65 -I firmware firmware/display_diag.s -o "$out/display_diag.o"
ld65 -C firmware/badge.cfg "$out/display_diag.o" -o "$out/display_diag.rom"
"$python" tests/native_display.py "$out/display_diag.rom" "$out/libhb_badge.so"
