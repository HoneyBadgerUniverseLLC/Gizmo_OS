#!/bin/sh
# Build GizmoOS independent RIA and VGA firmware.
#
# Usage: firmware/build.sh
#
# The physical RP6502 is a Pico 2 W (RP2350) RIA and a Pico 2 (RP2350) VGA,
# confirmed 2026-12-04. One build tree per role lives under
# build/firmware-rp2350-<role>. No image is flashed by this script; verify the
# board identity and recovery before flashing anything.
set -eu

cd "$(dirname "$0")"

SDK=${PICO_SDK_PATH:-$HOME/PicoOS/picocalc/pico-sdk}
TOOL=/Applications/ArmGNUToolchain/14.3.rel1/arm-none-eabi/bin

# Build and embed the native kernel image the RIA loads into the 65C02.
sh ../kernel/build.sh
python3 embed_kernel.py ../build/kernel/gizmo-kernel.bin ria/kernel_image.c

build_role() {
  role=$1
  host=${2:-OFF}
  storage=${3:-OFF}
  net=${4:-OFF}
  write=${5:-OFF}
  dir="../build/firmware-rp2350-${role}"
  if [ "$host" = ON ]; then dir="${dir}-keyboard"; fi
  if [ "$storage" = ON ]; then dir="../build/firmware-rp2350-${role}-storage"; fi
  if [ "$net" = ON ]; then dir="${dir}-net"; fi
  if [ "$write" = ON ]; then dir="${dir}-write"; fi
  mkdir -p "$dir"
  cmake -S . -B "$dir" \
    -DPICO_SDK_PATH="$SDK" \
    -DGIZMO_ROLE="$role" \
    -DGIZMO_MCU=rp2350 \
    -DGIZMO_KEYBOARD_HOST="$host" \
    -DGIZMO_STORAGE_HOST="$storage" \
    -DGIZMO_NET_DIAG="$net" \
    -DGIZMO_STORAGE_WRITE="$write" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$TOOL/arm-none-eabi-gcc" \
    -DCMAKE_ASM_COMPILER="$TOOL/arm-none-eabi-gcc" \
    -DCMAKE_CXX_COMPILER="$TOOL/arm-none-eabi-g++" \
    -DCMAKE_MAKE_PROGRAM="${CMAKE_MAKE_PROGRAM:-make}"
  cmake --build "$dir" -j 8
  echo "Built $role -> $dir/gizmo_${role}.uf2"
}

build_role ria
build_role vga
build_role ria ON

build_role ria ON ON

# Experimental read-write storage. Never flash without owner approval and a
# throwaway drive: this build can modify media.
build_role ria ON ON OFF ON

# Optional Wi-Fi diagnostic variant. It needs a local, git-ignored
# credentials header; without one the other builds are unaffected.
if [ -f ria/net_credentials.h ]; then
  build_role ria ON ON ON
else
  echo "Skipping network diagnostic variant: ria/net_credentials.h is absent"
fi
