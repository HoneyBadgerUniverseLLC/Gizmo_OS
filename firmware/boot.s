; SPDX-License-Identifier: GPL-3.0-only
.setcpu "65C02"
txbyte = $10
.segment "CODE"
reset:
    sei
    cld
    ldx #$ff
    txs
    lda #$88
    sta $80fd
    jsr delay
    jsr delay
    ldx #0
next_char:
    lda banner,x
    beq idle
    phx
    jsr putc
    plx
    inx
    bra next_char
idle:
    bra idle

; A=character; X and Y clobbered. 8N1, ~208 cycles/bit at 2 MHz.
; Every address in ROM space clocks both latches; $80ff blanks digits.
putc:
    sta txbyte
    ldy #8
    lda #0
    sta $80ff
    jsr delay
bits:
    lsr txbyte
    lda #0
    ror a
    sta $80ff
    jsr delay
    dey
    bne bits
    lda #$80
    sta $80ff
    jsr delay
    rts
delay:
    ldx #36
loop:
    dex
    bne loop
    rts
irq:
    rti
banner: .byte "HB_BADGE",13,10,0
.segment "VECTORS"
.word irq, reset, irq
