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
    cmp #19
    bne not_save
    jmp save
not_save:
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
    cpy #200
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
save:
    ldy #0
save_prompt_loop:
    lda save_prompt,y
    beq save_key
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra save_prompt_loop
save_key:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #'1'
    bcc save_cancel
    cmp #':'
    bcs save_cancel
    sta request+4
    ldx #<request
    ldy #>request
    GIZMO_CALL GIZMO_FILE_CREATE
    cmp #0
    beq saved
    cmp #11
    beq exists
    cmp #7
    beq readonly
    cmp #255
    beq readonly
    ldy #0
failure_loop:
    lda failure_text,y
    beq save_return
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra failure_loop
exists:
    ldy #0
exists_loop:
    lda exists_text,y
    beq save_return
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra exists_loop
readonly:
    ldy #0
readonly_loop:
    lda readonly_text,y
    beq save_return
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra readonly_loop
saved:
    ldy #0
saved_loop:
    lda saved_text,y
    beq save_return
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra saved_loop
save_cancel:
    jsr redraw
save_return:
    jmp read
request: .ascii "NOTE1.TXT"
    .byte 0,0,0,0
length: .byte 0,0
buffer: .space 200,0
save_prompt: .asciz "\r\nSave new NOTE1.TXT to NOTE9.TXT: choose 1-9 (other cancels): "
saved_text: .asciz "\r\nSaved. Continue editing or Esc to exit.\r\n"
exists_text: .asciz "\r\nFile exists; not overwritten. Choose another slot.\r\n"
readonly_text: .asciz "\r\nSave unavailable: read-only or old firmware.\r\n"
failure_text: .asciz "\r\nSave failed. No success assumed.\r\n"
header: .byte 27
    .asciz "[2JGizmo save editor | 200 bytes | Ctrl-S save new | Esc/Ctrl-C exits\r\n\r\n"
