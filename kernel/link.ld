ENTRY(_start)
SECTIONS {
  .text 0x0200 : { *(.text*) }
  .vectors 0xfffa : { KEEP(*(.vectors)) }
}
