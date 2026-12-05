#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/tests
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -Ifirmware/common tests/gfx_service_test.c firmware/common/gfx_service.c firmware/common/gfx_canvas.c -o build/tests/gfx-service
build/tests/gfx-service
