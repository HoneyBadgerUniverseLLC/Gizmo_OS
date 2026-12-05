.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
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
    beq done
    cmp #$1b
    beq done
    cmp #'0'
    bcc bad
    cmp #':'
    bcc decimal
    and #$df
    cmp #'A'
    bcc bad
    cmp #'G'
    bcs bad
    sec
    sbc #('A'-10)
    bra convert
decimal:
    sec
    sbc #'0'
convert:
    sta value
    ldy #0
bit_loop:
    lda value
    and masks,y
    beq zero
    ldx #'1'
    bra output
zero:
    ldx #'0'
output:
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    cpy #4
    bne bit_loop
    jsr newline
    bra _app_start
bad:
    ldx #'?'
    GIZMO_CALL GIZMO_PUTCHAR
    jsr newline
    bra _app_start
done:
    jsr newline
    lda #0
    rts
newline:
    ldx #13
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #10
    GIZMO_CALL GIZMO_PUTCHAR
    rts
masks: .byte 8,4,2,1
value: .byte 0
prompt: .asciz "Hex digit (Esc exits): "
