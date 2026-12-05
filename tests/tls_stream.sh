#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
SDK=${PICO_SDK_PATH:-$HOME/PicoOS/picocalc/pico-sdk}
SRC="$SDK/lib/mbedtls"
cfg="$PWD/firmware/ria/gizmo_mbedtls_config.h"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cmake -S "$SRC" -B build/host-tls-test -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DMBEDTLS_FATAL_WARNINGS=OFF -DMBEDTLS_CONFIG_FILE="$cfg" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/host-tls-test -j8 >/dev/null
python3 tests/tls_stream_fixture.py "$work" "$SRC" "$cfg"
