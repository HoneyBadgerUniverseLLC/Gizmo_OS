ENTRY(_start)
SECTIONS {
  .text 0x0200 : { *(.text*) }
  ASSERT(ADDR(.text) + SIZEOF(.text) <= 0x1000, "Kernel overlaps shell workspace")
  .vectors 0xfffa : { KEEP(*(.vectors)) }
}
