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
    sta cursor
    ldx #0
init:
    lda #'.'
    sta cells,x
    inx
    cpx #64
    beq 1f
    jmp init
1:
draw:
    SAY cls
    SAY help
    ldy #0
show:
    cpy cursor
    beq 1f
    jmp normal
1:
    OUT '@'
    jmp advance
normal:
    lda cells,y
    tax
    GIZMO_CALL GIZMO_PUTCHAR
advance:
    iny
    tya
    and #7
    beq 1f
    jmp more
1:
    jsr newline
more:
    cpy #64
    beq 1f
    jmp show
1:
    jsr get
    QUIT
    cmp #' '
    beq 1f
    jmp move
1:
    ldx cursor
    lda cells,x
    eor #('.'^'#')
    sta cells,x
    jmp draw
move:
    cmp #'w'
    beq 1f
    jmp down
1:
    lda #248
    jmp change
down:
    cmp #'s'
    beq 1f
    jmp left
1:
    lda #8
    jmp change
left:
    cmp #'a'
    beq 1f
    jmp right
1:
    lda #255
    jmp change
right:
    cmp #'d'
    beq 1f
    jmp draw
1:
    lda #1
change:
    clc
    adc cursor
    and #63
    sta cursor
    jmp draw
cls: .byte 27
    .asciz "[2J"
help: .asciz "Paint 8x8 | WASD, Space toggle, Esc exits | RAM\r\n"
cursor: .byte 0
cells: .space 64,0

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
