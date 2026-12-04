#!/bin/sh
# Build GizmoOS independent RIA and VGA bench firmware.
#
# Usage: firmware/build.sh [rp2350|rp2040]
#
# Produces one build tree per role under build/firmware-<mcu>-<role> so each
# role compiles against its own PICO_BOARD. No image is flashed by this
# script. Verify the board revision and recovery before flashing anything.
set -eu

cd "$(dirname "$0")"

MCU=${1:-rp2350}
case "$MCU" in
  rp2350|rp2040) ;;
  *) echo "usage: $0 [rp2350|rp2040]" >&2; exit 2 ;;
esac

SDK=${PICO_SDK_PATH:-$HOME/PicoOS/picocalc/pico-sdk}
TOOL=/Applications/ArmGNUToolchain/14.3.rel1/arm-none-eabi/bin

build_role() {
  role=$1
  dir="../build/firmware-${MCU}-${role}"
  mkdir -p "$dir"
  cmake -S . -B "$dir" \
    -DPICO_SDK_PATH="$SDK" \
    -DGIZMO_ROLE="$role" \
    -DGIZMO_MCU="$MCU" \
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
