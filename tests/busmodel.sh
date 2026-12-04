#!/bin/sh
# Host bus model test: build the native 65C02 kernel and boot it in the
# model, asserting the serial banner is produced through the RIA console
# window ($FFE0/$FFE1). Also validates the RIA register-window model itself.
# No stock firmware or emulator is involved.
set -eu
cd "$(dirname "$0")/.."
sh kernel/build.sh
python3 tests/busmodel/ria_test.py
python3 tests/busmodel/boot_test.py
