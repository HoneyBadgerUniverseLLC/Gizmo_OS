#!/bin/sh
# RP2350 Pico 2 (non-W) RIA. Separate offline image; never flashes a device.
set -eu
cd "$(dirname "$0")"
SDK=${PICO_SDK_PATH:-$HOME/PicoOS/picocalc/pico-sdk}
TOOL=${ARM_TOOLCHAIN_BIN:-/Applications/ArmGNUToolchain/14.3.rel1/arm-none-eabi/bin}
dir=../build/firmware-rp2350-ria-pico2-offline
sh ../kernel/build.sh
python3 embed_kernel.py ../build/kernel/gizmo-kernel.bin ria/kernel_image.c
cmake -S . -B "$dir" \
  -DPICO_SDK_PATH="$SDK" -DPICO_BOARD=pico2 \
  -DGIZMO_ROLE=ria -DGIZMO_MCU=rp2350 \
  -DGIZMO_KEYBOARD_HOST=ON -DGIZMO_STORAGE_HOST=ON \
  -DGIZMO_STORAGE_WRITE=OFF -DGIZMO_NET_DIAG=OFF \
  -DGIZMO_NET_CLIENT=OFF -DGIZMO_NET_TLS=OFF \
  -DGIZMO_PIO_BURST=ON -DGIZMO_PIO_PROFILE=1 -DGIZMO_FAST_PACED=OFF \
  -DGIZMO_COPROC=ON -DGIZMO_COPROC_RETURN=ON \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$TOOL/arm-none-eabi-gcc" \
  -DCMAKE_ASM_COMPILER="$TOOL/arm-none-eabi-gcc" \
  -DCMAKE_CXX_COMPILER="$TOOL/arm-none-eabi-g++" \
  -DCMAKE_MAKE_PROGRAM="${CMAKE_MAKE_PROGRAM:-make}"
cmake --build "$dir" -j 8
# Preserve the normal CMake artifact name and export a distinct flash filename.
cp "$dir/gizmo_ria.uf2" "$dir/gizmo_ria_pico2_offline.uf2"
echo "Built $dir/gizmo_ria_pico2_offline.uf2"
