; Native monitor adapter for Lee Davison's Enhanced BASIC.
; The interpreter resets the hardware stack, so preserve the calling
; shell's entire page zero and stack before entering it.
.setcpu "65C02"
.export V_INPT, V_OUTP, V_LOAD, V_SAVE, V_USR
.import LAB_COLD, LAB_FCER
.segment "STARTUP"
entry:
    sei
    cld
    tsx
    stx $fc80
    ldx #0
save_context:
    lda $0000,x
    sta $fd00,x
    lda $0100,x
    sta $fe00,x
    inx
    bne save_context
    jmp LAB_COLD
.segment "CODE"
V_INPT:
    bit $ffe0
    bvc no_input
    lda $ffe2
    cmp #27
    beq leave_basic
    sec
    rts
no_input:
    clc
    rts
V_OUTP:
    bit $ffe0
    bpl V_OUTP
    sta $ffe1
    rts
V_LOAD:
V_SAVE:
.ifndef EHBASIC_COPROC
V_USR:
.endif
    jmp LAB_FCER
leave_basic:
    sei
    cld
    ldx #0
restore_context:
    lda $fd00,x
    sta $0000,x
    lda $fe00,x
    sta $0100,x
    inx
    bne restore_context
    ldx $fc80
    txs
    lda #0
    rts
.ifdef EHBASIC_COPROC
    .include "coproc_usr.inc"
.endif
.segment "RODATA"
    .asciiz "Derived from EhBASIC"
