.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    ldy #0
intro_loop:
    lda intro,y
    beq start
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra intro_loop
start:
    lda #0
    sta length
read:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #3
    beq done
    cmp #$1b
    beq done
    cmp #13
    beq newline
    cmp #8
    beq erase
    cmp #127
    beq erase
    cmp #32
    bcc read
    cmp #127
    bcs read
    ldy length
    cpy #80
    bcs read
    sta buffer,y
    inc length
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    bra read
erase:
    lda length
    beq read
    dec length
    ldx #8
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #32
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #8
    GIZMO_CALL GIZMO_PUTCHAR
    bra read
newline:
    jsr crlf
    lda #0
    sta length
    bra read
done:
    jsr crlf
    ldy #0
replay:
    cpy length
    beq finish
    lda buffer,y
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra replay
finish:
    jsr crlf
    lda #0
    rts
crlf:
    ldx #13
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #10
    GIZMO_CALL GIZMO_PUTCHAR
    rts
length: .byte 0
buffer: .space 80,0
intro: .asciz "Scratchpad (80 chars per line, Esc echoes current line and exits).\r\n"
