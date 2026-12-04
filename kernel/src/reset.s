; Independent 65C02 reset entry. Console ABI v1 is a proposed Gizmo interface.
; $FFE0 READY (bit 7 TX ready, bit 6 RX ready); $FFE1 TX data; $FFE2 RX data.
.section .text,"ax",@progbits
.global _start
_start:
    sei
    cld
    ldx #$ff
    txs
    ldx #0
print_banner:
    lda banner,x
    beq console_loop
    jsr putc
    inx
    bra print_banner

; Echo loop: wait for a byte on RX, then write it back on TX. A carriage
; return is translated to CR LF so a line ends on its own line.
console_loop:
    lda $ffe0
    and #$40
    beq console_loop
    lda $ffe2
    cmp #$0d
    beq newline
    jsr putc
    bra console_loop
newline:
    lda #$0d
    jsr putc
    lda #$0a
    jsr putc
    bra console_loop

; putc: send A on the console, waiting while TX is not ready.
putc:
    pha
putc_wait:
    lda $ffe0
    bpl putc_wait
    pla
    sta $ffe1
    rts

banner:
    .asciz "GizmoOS native kernel\r\n"
.section .vectors,"a",@progbits
    .word console_loop
    .word _start
    .word console_loop
