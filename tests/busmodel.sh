#!/bin/sh
# Host bus model tests: build the native 65C02 kernel, boot it, assert the
# serial banner and console echo round trip, exercise the BRK system-call
# dispatcher, and load the kernel through the $FFF0 memory-load bootstrap
# loop. Also validates the RIA register-window model. No stock firmware or
# emulator is involved.
set -eu
cd "$(dirname "$0")/.."
sh kernel/build.sh
sh sdk/build-native-apps.sh
python3 tests/busmodel/ria_test.py
python3 tests/busmodel/boot_test.py
python3 tests/busmodel/syscall_test.py
python3 tests/busmodel/action_boot_test.py
python3 tests/busmodel/storage_test.py
python3 tests/busmodel/native_apps_test.py

python3 tests/busmodel/verified_boot_test.py

python3 tests/busmodel/tessera_test.py

python3 tests/busmodel/gfxdemo_test.py

python3 tests/busmodel/gfxcheck_test.py

python3 tests/busmodel/netpref_test.py

python3 tests/busmodel/sound_test.py

python3 tests/busmodel/life_test.py

python3 tests/busmodel/tessera_gfx_test.py

python3 tests/busmodel/management_test.py

python3 tests/busmodel/hardware_apps_test.py

python3 tests/hb_relay_test.py
python3 tests/hb_apps_test.py

python3 tests/hb_files_test.py

python3 tests/hb_package_run_test.py

python3 tests/busmodel/hblife_test.py
python3 tests/hb_life_cluster_test.py
python3 tests/hb_life_jobs_test.py
