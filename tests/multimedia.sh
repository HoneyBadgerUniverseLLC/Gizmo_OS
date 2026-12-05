#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/tests
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -Ifirmware/common tests/multimedia_test.c firmware/common/gfx_canvas.c firmware/common/audio_synth.c -o build/tests/multimedia
build/tests/multimedia
