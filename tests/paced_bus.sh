#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -I tests/mock_gpio \
    tests/paced_bus_test.c firmware/ria/paced_bus.c firmware/ria/bus_decode.c \
    -o "$tmp/paced_bus_test"
"$tmp/paced_bus_test"

"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -DGIZMO_FAST_PACED=1 -I tests/mock_gpio \
    tests/paced_bus_test.c firmware/ria/paced_bus.c firmware/ria/bus_decode.c \
    -o "$tmp/paced_bus_fast_test"
"$tmp/paced_bus_fast_test"
