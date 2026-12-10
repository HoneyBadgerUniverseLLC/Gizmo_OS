#!/bin/sh
# Portable native firmware component checks. No SDK or hardware required.
set -eu
cd "$(dirname "$0")/.."
for test in action boot bus_decode fat_ro fat_ro_geometry fat_rw ipc keyboard memload net_diag paced_bus phi2 ria_core sha256 storage_host storage_host_write storage_service storage_service_write vga_raster vgatext; do
    printf '\n-- %s --\n' "$test"
    sh "tests/$test.sh"
done
python3 tests/pio_cycle_test.py

# Four-node scheduler regression checks (model only).
python3 tools/hb_life_four.py --selftest
