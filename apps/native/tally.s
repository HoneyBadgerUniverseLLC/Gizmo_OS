.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
.macro SAY msg
    lda #<\msg
    ldx #>\msg
    jsr puts
.endm
.macro OUT ch
    ldx #\ch
    GIZMO_CALL GIZMO_PUTCHAR
.endm
.macro QUIT
    cmp #3
    bne 1f
    jmp exit
1:  cmp #27
    bne 1f
    jmp exit
1:
.endm
_app_start:
    lda #0
    sta total
    sta total+1
    sta count
    SAY intro
loop:
    SAY prompt
    jsr get
    QUIT
    cmp #'c'
    beq 1f
    jmp digit
1:
    jmp _app_start
digit:
    cmp #'0'
    bcs 1f
    jmp loop
1:
    cmp #':'
    bcc 1f
    jmp loop
1:
    sec
    sbc #'0'
    ldy count
    cpy #32
    bne 1f
    jmp full
1:
    sta entries,y
    clc
    adc total
    sta total
    lda total+1
    adc #0
    sta total+1
    inc count
    SAY result
    lda total+1
    jsr hex
    lda total
    jsr hex
    SAY cntmsg
    lda count
    jsr hex
    jsr newline
    jmp loop
full:
    SAY fullmsg
    jmp loop
intro: .asciz "Tally: add up to 32 single-digit entries. RAM only.\r\n"
prompt: .asciz "0-9 add, c clear, Esc exits: "
result: .asciz "Total (hex): "
cntmsg: .asciz " Count (hex): "
fullmsg: .asciz "Full; clear to start over.\r\n"
total: .word 0
count: .byte 0
entries: .space 32,0

exit:
    jsr newline
    lda #0
    rts
newline:
    OUT 13
    OUT 10
    rts
puts:
    sta $20
    stx $21
    ldy #0
1:  lda ($20),y
    beq 2f
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bne 1b
2:  rts
get:
    GIZMO_CALL GIZMO_GETCHAR
    rts
hex:
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    jsr nib
    pla
    and #15
nib:
    tay
    ldx digits,y
    GIZMO_CALL GIZMO_PUTCHAR
    rts
digits: .ascii "0123456789ABCDEF"
