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
    SAY intro
restart:
    lda #4
    sta xpos
    lda #4
    sta ypos
    ldx #0
init:
    lda initial,x
    sta lanes,x
    inx
    cpx #5
    beq 1f
    jmp init
1:
draw:
    SAY clear
    SAY intro
    ldx #0
row:
    stx rowidx
    lda lanes,x
    sta bits
    ldy #0
col:
    cpx ypos
    beq 1f
    jmp terrain
1:
    cpy xpos
    beq 1f
    jmp terrain
1:
    OUT 'F'
    asl bits
    jmp next
terrain:
    asl bits
    bcs 1f
    jmp free
1:
    OUT '#'
    jmp next
free:
    OUT '.'
next:
    ldx rowidx
    iny
    cpy #8
    beq 1f
    jmp col
1:
    jsr newline
    ldx rowidx
    inx
    cpx #5
    beq 1f
    jmp row
1:
    SAY prompt
    jsr get
    QUIT
    cmp #'w'
    beq 1f
    jmp down
1:
    dec ypos
    jmp advance
down:
    cmp #'s'
    beq 1f
    jmp left
1:
    lda ypos
    cmp #4
    bne 1f
    jmp advance
1:
    inc ypos
    jmp advance
left:
    cmp #'a'
    beq 1f
    jmp right
1:
    lda xpos
    bne 1f
    jmp advance
1:
    dec xpos
    jmp advance
right:
    cmp #'d'
    beq 1f
    jmp wait
1:
    lda xpos
    cmp #7
    bne 1f
    jmp advance
1:
    inc xpos
    jmp advance
wait:
    cmp #' '
    beq 1f
    jmp draw
1:
advance:
    lda ypos
    bne 1f
    jmp won
1:
    lda lanes+1
    asl a
    adc #0
    sta lanes+1
    lda lanes+2
    lsr a
    bcc 1f
    ora #$80
1:  sta lanes+2
    lda lanes+3
    asl a
    adc #0
    sta lanes+3
    ldx ypos
    ldy xpos
    lda lanes,x
    and masks,y
    bne 1f
    jmp draw
1:
    SAY crash
    jsr get
    QUIT
    jmp restart
won:
    SAY victory
    jmp exit
initial: .byte 0,$88,$22,$44,0
masks: .byte $80,$40,$20,$10,8,4,2,1
lanes: .space 5,0
xpos: .byte 0
ypos: .byte 0
bits: .byte 0
rowidx: .byte 0
clear: .byte 27
    .asciz "[2J"
intro: .asciz "Frog crossing - turn-based, avoid #, reach top\r\n"
prompt: .asciz "WASD/Space, Esc exits: "
crash: .asciz "\r\nHit! Press any key to restart or Esc."
victory: .asciz "\r\nCrossing complete!"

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
