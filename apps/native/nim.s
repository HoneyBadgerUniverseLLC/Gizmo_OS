.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    lda #7
    sta remaining
    ldy #0
intro_loop:
    lda intro,y
    beq turn
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra intro_loop
turn:
    lda remaining
    clc
    adc #'0'
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    ldy #0
prompt_loop:
    lda prompt,y
    beq read
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra prompt_loop
read:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #3
    beq exit
    cmp #$1b
    beq exit
    cmp #'1'
    bcc invalid
    cmp #'4'
    bcs invalid
    sec
    sbc #'0'
    sta take
    lda remaining
    cmp take
    bcc invalid
    sec
    sbc take
    sta remaining
    beq won
    ; Leave a multiple of four when possible, otherwise take one.
    and #3
    bne cpu_take
    lda #1
cpu_take:
    sta take
    ldy #0
cpu_loop:
    lda cpu_msg,y
    beq cpu_number
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra cpu_loop
cpu_number:
    lda take
    clc
    adc #'0'
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    jsr newline
    lda remaining
    sec
    sbc take
    sta remaining
    bne turn
    ldy #0
lost_loop:
    lda lost,y
    beq exit
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra lost_loop
won:
    ldy #0
won_loop:
    lda win,y
    beq exit
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra won_loop
invalid:
    ldx #'?'
    GIZMO_CALL GIZMO_PUTCHAR
    jsr newline
    jmp turn
exit:
    jsr newline
    lda #0
    rts
newline:
    ldx #13
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #10
    GIZMO_CALL GIZMO_PUTCHAR
    rts
remaining: .byte 0
take: .byte 0
intro: .asciz "Nim: take the last stone to win.\r\n"
prompt: .asciz " left. Take 1-3 (Esc exits): "
cpu_msg: .asciz "\r\nComputer takes "
win: .asciz "\r\nYou win!"
lost: .asciz "Computer wins!"
