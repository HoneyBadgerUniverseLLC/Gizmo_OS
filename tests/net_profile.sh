#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/tests
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -Ifirmware/common tests/net_profile_test.c firmware/common/net_profile.c firmware/common/net_client_protocol.c -o build/tests/net-profile
build/tests/net-profile
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -DGIZMO_PROFILE_TEST -Itests/mock_profile -Ifirmware/common -Ifirmware/ria tests/profile_flash_test.c firmware/common/net_profile.c firmware/common/net_client_protocol.c firmware/ria/profile_flash.c -o build/tests/profile-flash
build/tests/profile-flash
