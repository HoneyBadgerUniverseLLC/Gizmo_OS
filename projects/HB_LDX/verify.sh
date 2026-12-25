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
"$python" firmware/apps/basic/m6502_to_ca65.py --platform ldx --output "$out/basic.s"
ca65 --cpu 6502 "$out/basic.s" -o "$out/basic.o"
ld65 -C firmware/ldx.cfg "$out/boot.o" "$out/basic.o" -m "$out/hb_ldx.map" -Ln "$out/hb_ldx.lbl" -o "$out/hb_ldx.rom"
"$python" tests/boot_smoke.py "$out/hb_ldx.rom"
# Independent compiled CPU core: same ROM, separate execution path.
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -shared -fPIC native/cpu.c -o "$out/libhb_ldx.so"
"$python" tests/native_boot.py "$out/hb_ldx.rom" "$out/libhb_ldx.so"
"$python" tests/cpu_differential.py "$out/libhb_ldx.so"
"$python" tests/indexed_modes.py "$out/libhb_ldx.so"
ca65 -D SERIAL_DIAG=1 -I firmware firmware/boot.s -o "$out/serial_diag.o"
ld65 -C firmware/ldx.cfg "$out/serial_diag.o" -o "$out/serial_diag.rom"
"$python" tests/native_serial.py "$out/serial_diag.rom" "$out/libhb_ldx.so"
"$python" tests/native_tessera.py "$out/hb_ldx.rom" "$out/libhb_ldx.so"
"$python" tests/native_pilot.py "$out/hb_ldx.rom" "$out/libhb_ldx.so"
"$python" tests/decimal.py "$out/libhb_ldx.so"
"$python" tests/basic_cpu_modes.py "$out/libhb_ldx.so"
"$python" tests/cpu_completion.py "$out/libhb_ldx.so"
"$python" tests/native_basic.py "$out/hb_ldx.rom" "$out/libhb_ldx.so"
ca65 -I firmware firmware/display_diag.s -o "$out/display_diag.o"
ld65 -C firmware/ldx.cfg "$out/display_diag.o" -o "$out/display_diag.rom"
"$python" tests/native_display.py "$out/display_diag.rom" "$out/libhb_ldx.so"
