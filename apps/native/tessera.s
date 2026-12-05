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
_app_start:
    lda #0
    sta cursor
    jsr clear
    jsr glider
draw:
    SAY cls
    SAY help
    lda #0
    sta pos
display:
    ldx pos
    lda indices,x
    tax
    lda board,x
    beq dead
    lda #'#'
    bne symbol
dead:
    lda #'.'
symbol:
    ldx pos
    cpx cursor
    bne emit
    cmp #'#'
    beq livecursor
    lda #'+'
    bne emit
livecursor:
    lda #'@'
emit:
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    inc pos
    lda pos
    and #7
    bne more
    OUT 13
    OUT 10
more:
    lda pos
    cmp #64
    bne display
    GIZMO_CALL GIZMO_GETCHAR
    cmp #27
    beq quit
    cmp #3
    beq quit
    cmp #'n'
    bne notstep
    jsr step
    jmp draw
notstep:
    cmp #'c'
    bne notclear
    jsr clear
    jmp draw
notclear:
    cmp #'g'
    bne notglider
    jsr clear
    jsr glider
    jmp draw
notglider:
    cmp #' '
    bne movement
    ldx cursor
    lda indices,x
    tax
    lda board,x
    eor #1
    sta board,x
    jmp draw
movement:
    cmp #'w'
    bne down
    lda #248
    bne move
down:
    cmp #'s'
    bne left
    lda #8
    bne move
left:
    cmp #'a'
    bne right
    lda #255
    bne move
right:
    cmp #'d'
    bne redraw
    lda #1
move:
    clc
    adc cursor
    and #63
    sta cursor
redraw:
    jmp draw
quit:
    lda #0
    rts
clear:
    ldx #99
    lda #0
zero:
    sta board,x
    sta nextboard,x
    dex
    bpl zero
    rts
glider:
    lda #1
    sta board+12
    sta board+23
    sta board+31
    sta board+32
    sta board+33
    rts
step:
    ldy #0
compute:
    ldx indices,y
    clc
    lda board-11,x
    adc board-10,x
    adc board-9,x
    adc board-1,x
    adc board+1,x
    adc board+9,x
    adc board+10,x
    adc board+11,x
    cmp #3
    beq born
    cmp #2
    bne dies
    lda board,x
    jmp store
born:
    lda #1
    bne store
dies:
    lda #0
store:
    sta nextboard,x
    iny
    cpy #64
    bne compute
    ldx #99
copy:
    lda nextboard,x
    sta board,x
    dex
    bpl copy
    rts
puts:
    sta $20
    stx $21
    ldy #0
print:
    lda ($20),y
    beq done
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bne print
done:
    rts
cls: .byte 27
    .asciz "[2J"
help: .asciz "TesseraGrid | WASD move, SPACE toggle, N step, C clear, G glider, ESC exit\r\n"
cursor: .byte 0
pos: .byte 0
indices:
    .byte 11,12,13,14,15,16,17,18
    .byte 21,22,23,24,25,26,27,28
    .byte 31,32,33,34,35,36,37,38
    .byte 41,42,43,44,45,46,47,48
    .byte 51,52,53,54,55,56,57,58
    .byte 61,62,63,64,65,66,67,68
    .byte 71,72,73,74,75,76,77,78
    .byte 81,82,83,84,85,86,87,88
board: .space 100,0
nextboard: .space 100,0
