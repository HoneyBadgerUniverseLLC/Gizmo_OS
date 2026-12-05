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
    SAY title
    lda #8
    sta cells
draw:
    lda cells
    sta bits
    ldy #8
pixel:
    asl bits
    bcs 1f
    jmp blank
1:
    OUT '#'
    jmp next
blank:
    OUT '.'
next:
    dey
    beq 1f
    jmp pixel
1:
    jsr newline
    SAY prompt
    jsr get
    QUIT
    lda cells
    asl a
    sta bits
    lda cells
    lsr a
    eor bits
    sta cells
    jmp draw
title: .asciz "Rule 90 cellular automaton\r\n"
prompt: .asciz "Step (any key) or Esc: "
cells: .byte 0
bits: .byte 0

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
