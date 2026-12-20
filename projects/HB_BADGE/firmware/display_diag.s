; SPDX-License-Identifier: GPL-3.0-only
; Original emulator display diagnostic. One active digit at a time.
.setcpu "65C02"
.segment "CODE"
reset:
    sei
    cld
    ldx #$ff
    txs
scan:
    ldx #0
next:
    lda addresses,x
    tay
    lda patterns,x
    sta $8000,y
    ldy #100
delay:
    dey
    bne delay
    inx
    cpx #7
    bne next
    bra scan

; Each digit active-low, D7 idle TX high. Display "6502 65".
addresses: .byte $fd,$fb,$f7,$ef,$df,$bf,$7f
patterns:  .byte $fb,$fa,$bf,$dd,$80,$fb,$fa
.segment "VECTORS"
.word reset,reset,reset
