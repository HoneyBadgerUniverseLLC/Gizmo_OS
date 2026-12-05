ENTRY(_app_start)
SECTIONS {
  .text 0x2000 : { *(.text*) *(.rodata*) }
  ASSERT(_app_start == 0x2000, "Entry must be at app base")
  ASSERT(ADDR(.text) + SIZEOF(.text) <= 0xff00, "Application exceeds slot")
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "SDK v1 requires explicit runtime workspace")
}
