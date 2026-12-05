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
    ldx #0
init:
    txa
    clc
    adc #'1'
    sta board,x
    inx
    cpx #9
    beq 1f
    jmp init
1:
    lda #'X'
    sta player
    lda #0
    sta moves
turn:
    SAY title
    ldy #0
show:
    lda board,y
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    cpy #3
    bne 1f
    jmp rowbreak
1:
    cpy #6
    bne 1f
    jmp rowbreak
1:
    cpy #9
    beq 1f
    jmp show
1:
    jmp ask
rowbreak:
    jsr newline
    jmp show
ask:
    jsr newline
    ldx player
    GIZMO_CALL GIZMO_PUTCHAR
    SAY prompt
    jsr get
    QUIT
    cmp #'1'
    bcs 1f
    jmp ask
1:
    cmp #':'
    bcc 1f
    jmp ask
1:
    sec
    sbc #'1'
    tax
    lda board,x
    cmp #'X'
    bne 1f
    jmp ask
1:
    cmp #'O'
    bne 1f
    jmp ask
1:
    lda player
    sta board,x
    inc moves
    ldy #0
check:
    ldx lines,y
    lda board,x
    cmp player
    beq 1f
    jmp skip
1:
    ldx lines+1,y
    lda board,x
    cmp player
    beq 1f
    jmp skip
1:
    ldx lines+2,y
    lda board,x
    cmp player
    bne 1f
    jmp win
1:
skip:
    iny
    iny
    iny
    cpy #24
    beq 1f
    jmp check
1:
    lda moves
    cmp #9
    bne 1f
    jmp tie
1:
    lda player
    eor #('X'^'O')
    sta player
    jmp turn
win:
    jsr newline
    ldx player
    GIZMO_CALL GIZMO_PUTCHAR
    SAY won
    jmp exit
tie:
    SAY draw
    jmp exit
board: .space 9,0
player: .byte 0
moves: .byte 0
lines: .byte 0,1,2,3,4,5,6,7,8,0,3,6,1,4,7,2,5,8,0,4,8,2,4,6
title: .asciz "\r\nTic-tac-toe (two players)\r\n"
prompt: .asciz " move 1-9 (Esc exits): "
won: .asciz " wins!"
draw: .asciz "\r\nDraw."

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
