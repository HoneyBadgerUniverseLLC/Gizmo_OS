; SPDX-License-Identifier: GPL-3.0-only
.setcpu "65C02"
txbyte = $10
rxbit = $11
rxbyte = $12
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
    beq monitor
    phx
    jsr putc
    plx
    inx
    bra next_char
monitor:
    jsr getbyte
.ifdef SERIAL_DIAG
    jsr putc
    bra monitor
.else
    cmp #'T'
    bne not_tessera
    jsr tessera_entry
    bra monitor
not_tessera:
    cmp #'P'
    bne not_pilot
    ; probe mirrored RAM while preserving both bytes
    lda $0200
    sta $13
    lda $0a00
    sta $14
    lda #$55
    sta $0200
    lda #$aa
    sta $0a00
    ldx #0
    lda $0200
    cmp #$55
    bne pilot_probe_done
    inx
pilot_probe_done:
    lda $14
    sta $0a00
    lda $13
    sta $0200
    txa
    beq pilot_small
    jsr pilot_entry
    bra monitor
pilot_small:
    ldx #0
pilot_small_loop:
    lda pilot_ram_msg,x
    beq monitor
    phx
    jsr putc
    plx
    inx
    bra pilot_small_loop
pilot_ram_msg: .byte "PILOT needs 16 or 32 KiB RAM",13,10,0
not_pilot:
    cmp #'B'
    bne not_basic
    jsr basic_entry
    bra monitor
not_basic:
    cmp #'?'
    beq :+
    jmp monitor
:
    ldx #0
help_loop:
    lda help_message,x
    bne :+
    jmp monitor
:
    phx
    jsr putc
    plx
    inx
    bra help_loop
help_message: .byte "T: TesseraGrid, P: HB PILOT, B: HB BASIC, ?: help",13,10,0
.endif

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
; Independently designed IRQ-pin sample gate. RX low asserts IRQ;
; detection uses actual CPU IRQ entry, not a fictitious input register.
; A=0/1, X clobbered, Y preserved. Both paths have equal nominal cycles.
getbit:
    lda #1
    sta rxbit
    cli
    nop
    sei
    lda rxbit
    beq bit_low
    ldx #8
pad_high:
    dex
    bne pad_high
    bit rxbit
bit_low:
    rts

; Each polling iteration observes the pin about once per 75 cycles.
; Sample the first data bit roughly 276 cycles after the low start probe,
; then subsequent bits at ~209 cycle intervals. Reject a low stop bit.
getbyte:
wait_high:
    jsr getbit
    beq wait_high
wait_start:
    jsr getbit
    bne wait_start
    stz rxbyte
    ldy #8
    jsr delay
receive_bits:
    jsr getbit
    lsr a
    ror rxbyte
    dey
    beq check_stop
    jsr rx_delay
    bra receive_bits
check_stop:
    jsr rx_delay
    jsr getbit
    beq getbyte
    lda rxbyte
    rts
rx_delay:
    ldx #22
rx_wait:
    dex
    bne rx_wait
    rts

; Preserve A/X and force I in the stacked status so a continuously low
; pin cannot immediately re-enter the handler on RTI.
irq:
    pha
    phx
    tsx
    lda $0103,x
    ora #$04
    sta $0103,x
    stz rxbit
    plx
    pla
    rti
banner: .byte "HB_BADGE",13,10,0
.ifndef SERIAL_DIAG
.include "apps/tessera.s"
.include "apps/pilot.s"
.include "apps/basic/badge_adapter.s"
.endif
.segment "VECTORS"
.word irq, reset, irq
