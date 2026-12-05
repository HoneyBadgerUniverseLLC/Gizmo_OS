ENTRY(_start)
SECTIONS {
  .text 0x0200 : { *(.text*) }
  /* The shell workspace sits at $1E00; the app slot starts at $2000. */
  ASSERT(ADDR(.text) + SIZEOF(.text) <= 0x1e00, "Kernel overlaps shell workspace")
  .vectors 0xfffa : { KEEP(*(.vectors)) }
}
