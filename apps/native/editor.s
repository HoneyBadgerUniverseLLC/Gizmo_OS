.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
; In-memory multiline editor. Redraw uses only VGA-supported ESC[2J.
_app_start:
    lda #0
    sta length
    jsr redraw
read:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #3
    beq done
    cmp #27
    beq done
    cmp #8
    beq erase
    cmp #127
    beq erase
    cmp #13
    beq append
    cmp #32
    bcc read
    cmp #127
    bcs read
append:
    ldy length
    cpy #240
    bcs full
    sta buffer,y
    inc length
    jsr redraw
    bra read
erase:
    lda length
    beq read
    dec length
    jsr redraw
    bra read
full:
    ldx #7
    GIZMO_CALL GIZMO_PUTCHAR
    bra read
done:
    jsr newline
    lda #0
    rts
redraw:
    ldy #0
header_loop:
    lda header,y
    beq body
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra header_loop
body:
    ldy #0
body_loop:
    cpy length
    beq end
    lda buffer,y
    cmp #13
    bne char
    jsr newline
    bra advance
char:
    tax
    GIZMO_CALL GIZMO_PUTCHAR
advance:
    iny
    bra body_loop
end:
    rts
newline:
    ldx #13
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #10
    GIZMO_CALL GIZMO_PUTCHAR
    rts
length: .byte 0
buffer: .space 240,0
header: .byte 27
    .asciz "[2JGizmo editor | 240 bytes | Backspace, Enter, Esc/Ctrl-C exits | RAM only\r\n\r\n"
