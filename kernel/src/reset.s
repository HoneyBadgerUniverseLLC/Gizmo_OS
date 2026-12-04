; Independent 65C02 reset entry. Console ABI v1 is a proposed Gizmo interface.
; $FFE0 bit 7: TX ready; $FFE1: TX data.
.section .text,"ax",@progbits
.global _start
_start:
    sei
    cld
    ldx #$ff
    txs
    ldx #0
next:
    lda banner,x
    beq idle
    pha
wait_tx:
    lda $ffe0
    bpl wait_tx
    pla
    sta $ffe1
    inx
    bra next
idle:
    bra idle
banner:
    .asciz "GizmoOS native kernel\r\n"
.section .vectors,"a",@progbits
    .word idle
    .word _start
    .word idle
