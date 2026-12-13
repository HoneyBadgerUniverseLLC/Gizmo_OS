cmake_minimum_required(VERSION 3.28)
include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)
project(Gizmo VERSION 0.1.0 LANGUAGES C CXX ASM)
# Match the emulator CLI used by the native regression harness.
set(RP6502_EMU_VERSION 0.45)
add_executable(gizmo src/main.c src/shell.c src/platform.c src/ui.c)
target_compile_definitions(gizmo PRIVATE GIZMO_NATIVE=1)
target_include_directories(gizmo PRIVATE include)
rp6502_align(gizmo "XRAM_.*")
rp6502_executable(gizmo DATA default RESET default)

# The resource budget check runs as part of the build and fails it when the
# packaged ROM or RP6502 memory footprint exceeds the documented baseline.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
get_filename_component(GIZMO_LLVM_BIN "${CMAKE_C_COMPILER}" DIRECTORY)
find_program(GIZMO_LLVM_SIZE llvm-size HINTS "${GIZMO_LLVM_BIN}" NO_DEFAULT_PATH)
add_custom_command(TARGET gizmo POST_BUILD
  COMMAND "${Python3_EXECUTABLE}"
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/gizmo_size.py"
          "$<TARGET_FILE_DIR:gizmo>/gizmo.elf"
          "$<TARGET_FILE_DIR:gizmo>/gizmo.rp6502"
          --llvm-size "${GIZMO_LLVM_SIZE}"
          --check
  COMMENT "Checking Gizmo resource budget"
  VERBATIM)

# Single local validation task: drive the shell in the RP6502 emulator.
# Run with `ctest --test-dir build/llvm-mos/release`.
rp6502_test(NAME gizmo.shell
  COMMAND tests/native/shell_test.py $<TARGET_PROPERTY:gizmo,RP6502_ROM>)

# Scripted interface navigation and screenshots in the RP6502 emulator.
rp6502_test(NAME gizmo.interface
  COMMAND tests/native/interface_test.py $<TARGET_PROPERTY:gizmo,RP6502_ROM>)

# Sample applications, built as ordinary RP6502 ROMs.
add_executable(hello_c apps/hello.c)
target_include_directories(hello_c PRIVATE include)
rp6502_executable(hello_c DATA default RESET default)

add_executable(hello_asm apps/hello_asm.s)
rp6502_executable(hello_asm DATA default RESET default)

# Application model test: boot each sample ROM and run one from the shell.
rp6502_test(NAME gizmo.apps
  COMMAND tests/native/apps_test.py
          $<TARGET_PROPERTY:gizmo,RP6502_ROM>
          $<TARGET_PROPERTY:hello_c,RP6502_ROM>
          $<TARGET_PROPERTY:hello_asm,RP6502_ROM>)
