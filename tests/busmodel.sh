#!/bin/sh
# Host bus model tests: build the native 65C02 kernel, boot it, assert the
# serial banner and console echo round trip, and exercise the BRK system-call
# dispatcher (GET_VERSION, GETCHAR, PUTCHAR). Also validates the RIA
# register-window model. No stock firmware or emulator is involved.
set -eu
cd "$(dirname "$0")/.."
sh kernel/build.sh
python3 tests/busmodel/ria_test.py
python3 tests/busmodel/boot_test.py
python3 tests/busmodel/syscall_test.py
