cmake_minimum_required(VERSION 3.21)

# GizmoOS independent Pico firmware.
#
# Experimental RIA diagnostic boot and VGA bench firmware. Neither is
# physically qualified or ready for distribution.
#
# One role is built per configure invocation. Board selection is per-role:
#   GIZMO_ROLE=ria  GIZMO_MCU=rp2350 -> PICO_BOARD=pico2_w (default)
#   GIZMO_ROLE=vga  GIZMO_MCU=rp2350 -> PICO_BOARD=pico2
#   GIZMO_ROLE=*    GIZMO_MCU=rp2040 -> PICO_BOARD=pico
# An explicit -DPICO_BOARD=... always wins. Build with firmware/build.sh.

option(GIZMO_KEYBOARD_HOST "Build standalone RIA USB-host keyboard variant" OFF)
option(GIZMO_STORAGE_HOST "Enable experimental read-only MSC alongside keyboard" OFF)
option(GIZMO_NET_DIAG "Build the experimental Wi-Fi diagnostic link" OFF)
option(GIZMO_STORAGE_WRITE "Build experimental read-write storage" OFF)
option(GIZMO_COPROC "Experimental forward-only VGA compute worker" OFF)
option(GIZMO_FAST_PACED "Bench-only shorter paced bus delays (read-only RIA)" OFF)
option(GIZMO_PIO_BURST "Bench-only hardware-timed bounded SRAM bursts" OFF)
set(GIZMO_PIO_PROFILE "1" CACHE STRING "PIO bench profile: 1=8 MHz SM, 2=16 MHz SM")
set_property(CACHE GIZMO_PIO_PROFILE PROPERTY STRINGS 1 2)
if(NOT GIZMO_PIO_PROFILE MATCHES "^[12]$")
  message(FATAL_ERROR "Only PIO profiles 1 and 2 are supported")
endif()
if(GIZMO_PIO_PROFILE STREQUAL "2" AND NOT GIZMO_PIO_BURST)
  message(FATAL_ERROR "PIO profile 2 requires GIZMO_PIO_BURST")
endif()

if(GIZMO_PIO_BURST AND (NOT GIZMO_STORAGE_HOST OR GIZMO_STORAGE_WRITE OR GIZMO_NET_DIAG OR GIZMO_FAST_PACED))
  message(FATAL_ERROR "PIO burst requires read-only storage and no other timing trial")
endif()

if(GIZMO_FAST_PACED AND (NOT GIZMO_STORAGE_HOST OR GIZMO_STORAGE_WRITE OR GIZMO_NET_DIAG))
  message(FATAL_ERROR "Fast paced profile requires read-only storage without networking")
endif()

if(GIZMO_STORAGE_HOST AND NOT GIZMO_KEYBOARD_HOST)
  message(FATAL_ERROR "Storage host requires keyboard host mode")
endif()
if(GIZMO_STORAGE_WRITE AND NOT GIZMO_STORAGE_HOST)
  message(FATAL_ERROR "Read-write storage requires the storage host build")
endif()
if(GIZMO_NET_DIAG)
  if(NOT GIZMO_ROLE STREQUAL "ria")
    message(FATAL_ERROR "The diagnostic link is RIA only")
  endif()
  if(NOT EXISTS ${CMAKE_CURRENT_LIST_DIR}/ria/net_credentials.h)
    message(FATAL_ERROR
      "GIZMO_NET_DIAG needs a local firmware/ria/net_credentials.h. Copy "
      "net_credentials.example.h, fill in your own network and a fresh "
      "32-byte pairing key, and keep it out of version control. Networking "
      "is off at boot until association succeeds.")
  endif()
endif()
set(GIZMO_ROLE "ria" CACHE STRING "Firmware role to build: ria or vga")
set(GIZMO_MCU "rp2350" CACHE STRING "MCU generation (rp2350 only; the physical board is a Pico 2 W RIA + Pico 2 VGA)")
set_property(CACHE GIZMO_ROLE PROPERTY STRINGS ria vga)
set_property(CACHE GIZMO_MCU PROPERTY STRINGS rp2350)

if(NOT GIZMO_ROLE STREQUAL "ria" AND NOT GIZMO_ROLE STREQUAL "vga")
  message(FATAL_ERROR "GIZMO_ROLE must be 'ria' or 'vga'")
endif()
if(NOT GIZMO_MCU STREQUAL "rp2350")
  message(FATAL_ERROR
    "GIZMO_MCU must be 'rp2350': the physical RP6502 is a Pico 2 W RIA + "
    "Pico 2 VGA (confirmed 2026-12-04), and its stock firmware and the bus "
    "PIO (mov pindirs) are RP2350-only.")
endif()

# Resolve the board before pico_sdk_import, which otherwise defaults to pico.
if(NOT DEFINED PICO_BOARD)
  if(GIZMO_ROLE STREQUAL "ria")
    set(PICO_BOARD "pico2_w" CACHE STRING "Pico board" FORCE)
  else()
    set(PICO_BOARD "pico2" CACHE STRING "Pico board" FORCE)
  endif()
endif()

include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(gizmo_firmware_${GIZMO_ROLE} C CXX ASM)
pico_sdk_init()

add_executable(gizmo_${GIZMO_ROLE} ${GIZMO_ROLE}/main.c)
target_include_directories(gizmo_${GIZMO_ROLE} PRIVATE common)
target_sources(gizmo_${GIZMO_ROLE} PRIVATE common/ipc.c)
if(GIZMO_COPROC)
  if(GIZMO_ROLE STREQUAL "ria" AND (NOT GIZMO_STORAGE_HOST OR GIZMO_STORAGE_WRITE OR GIZMO_NET_DIAG))
    message(FATAL_ERROR "Coprocessor RIA trial requires read-only storage")
  endif()
  target_compile_definitions(gizmo_${GIZMO_ROLE} PRIVATE GIZMO_COPROC=1)
  target_sources(gizmo_${GIZMO_ROLE} PRIVATE common/coproc.c common/sha256.c)
  if(GIZMO_ROLE STREQUAL "vga")
    target_sources(gizmo_vga PRIVATE vga/coproc_worker.c)
    pico_set_program_name(gizmo_vga "gizmo_vga_coproc1")
  endif()
endif()

if(GIZMO_ROLE STREQUAL "vga")
  target_sources(gizmo_${GIZMO_ROLE} PRIVATE common/vgatext.c common/vga_raster.c vga/scanout.c)
  pico_generate_pio_header(gizmo_${GIZMO_ROLE} ${CMAKE_CURRENT_LIST_DIR}/vga/scanout.pio)
  target_link_libraries(gizmo_${GIZMO_ROLE} PRIVATE hardware_pio hardware_dma hardware_clocks)
endif()
if(GIZMO_ROLE STREQUAL "ria")
  target_sources(gizmo_${GIZMO_ROLE} PRIVATE
    common/ria_core.c
    common/ria_console.c
    common/boot.c
    common/memload.c
    common/action.c
    ria/phi2.c
    ria/bus.c
    ria/paced_bus.c
    ria/bus_decode.c
    ria/kernel_image.c)
  target_include_directories(gizmo_${GIZMO_ROLE} PRIVATE ria)
  pico_generate_pio_header(gizmo_${GIZMO_ROLE} ${CMAKE_CURRENT_LIST_DIR}/ria/phi2.pio)
  pico_generate_pio_header(gizmo_${GIZMO_ROLE} ${CMAKE_CURRENT_LIST_DIR}/ria/bus.pio)
  target_link_libraries(gizmo_${GIZMO_ROLE} PRIVATE hardware_pio hardware_clocks)
endif()
target_link_libraries(gizmo_${GIZMO_ROLE} PRIVATE pico_stdlib pico_multicore hardware_uart)
if(GIZMO_STORAGE_WRITE AND NOT GIZMO_STORAGE_HOST)
  message(FATAL_ERROR "Read-write storage requires the storage host build")
endif()
if(GIZMO_NET_DIAG)
  target_sources(gizmo_ria PRIVATE common/net_diag.c common/sha256.c ria/net_link.c)
  target_compile_definitions(gizmo_ria PRIVATE GIZMO_NET_DIAG=1)
  target_link_libraries(gizmo_ria PRIVATE pico_cyw43_arch_lwip_poll)
endif()
if(GIZMO_KEYBOARD_HOST)
  if(NOT GIZMO_ROLE STREQUAL "ria")
    message(FATAL_ERROR "Keyboard host mode is RIA only")
  endif()
  target_sources(gizmo_ria PRIVATE common/keyboard.c ria/usb_host/keyboard_host.c)
  target_include_directories(gizmo_ria PRIVATE ria/usb_host)
  target_compile_definitions(gizmo_ria PRIVATE GIZMO_KEYBOARD_HOST=1)
  target_link_libraries(gizmo_ria PRIVATE tinyusb_host)
  if(GIZMO_STORAGE_HOST)
    target_sources(gizmo_ria PRIVATE common/fat_ro.c common/storage_service.c
      ria/usb_host/storage_host.c)
    target_compile_definitions(gizmo_ria PRIVATE GIZMO_STORAGE_HOST=1)
    if(GIZMO_STORAGE_WRITE)
      target_sources(gizmo_ria PRIVATE common/fat_rw.c)
      target_compile_definitions(gizmo_ria PRIVATE GIZMO_STORAGE_WRITE=1)
      pico_set_program_name(gizmo_ria "gizmo_ria_write")
    elseif(NOT GIZMO_NET_DIAG)
      if(GIZMO_PIO_BURST)
        target_sources(gizmo_ria PRIVATE ria/pio_burst.c)
        pico_generate_pio_header(gizmo_ria ${CMAKE_CURRENT_LIST_DIR}/ria/paced_burst.pio)
        target_compile_definitions(gizmo_ria PRIVATE GIZMO_PIO_BURST=1)
        if(GIZMO_PIO_PROFILE STREQUAL "2")
          target_compile_definitions(gizmo_ria PRIVATE GIZMO_PIO_PROFILE2=1)
          if(NOT GIZMO_COPROC)
          pico_set_program_name(gizmo_ria "gizmo_ria_storage_pio2")
        endif()
        else()
          if(NOT GIZMO_COPROC)
            pico_set_program_name(gizmo_ria "gizmo_ria_storage_pio1")
          endif()
        endif()
      elseif(GIZMO_FAST_PACED)
        target_compile_definitions(gizmo_ria PRIVATE GIZMO_FAST_PACED=1)
        if(NOT GIZMO_COPROC)
          pico_set_program_name(gizmo_ria "gizmo_ria_storage_fast1")
        endif()
      else()
        if(NOT GIZMO_COPROC)
          pico_set_program_name(gizmo_ria "gizmo_ria_storage")
        endif()
      endif()
    endif()
  else()
    if(GIZMO_STORAGE_WRITE AND NOT GIZMO_STORAGE_HOST)
  message(FATAL_ERROR "Read-write storage requires the storage host build")
endif()
if(GIZMO_NET_DIAG)
      pico_set_program_name(gizmo_ria "gizmo_ria_net")
    else()
      pico_set_program_name(gizmo_ria "gizmo_ria_keyboard")
    endif()
  endif()
  pico_enable_stdio_usb(gizmo_ria 0)
else()
  pico_enable_stdio_usb(gizmo_${GIZMO_ROLE} 1)
endif()
if(GIZMO_COPROC AND GIZMO_ROLE STREQUAL "ria")
  pico_set_program_name(gizmo_ria "gizmo_ria_coproc1")
endif()
pico_enable_stdio_uart(gizmo_${GIZMO_ROLE} 0)
pico_add_extra_outputs(gizmo_${GIZMO_ROLE})
