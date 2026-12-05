.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
; Small interactive Forth-style stack machine, 8-bit modular arithmetic.
_app_start:
    lda #0
    sta depth
    ldy #0
banner_loop:
    lda banner,y
    beq read
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra banner_loop
read:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #3
    beq exit_key
    cmp #27
    bne not_exit
exit_key:
    jmp done
not_exit:
    cmp #32
    beq read
    cmp #13
    beq read
    cmp #10
    beq read
    cmp #'+'
    bne dispatch_skip_28
    jmp add
dispatch_skip_28:
    cmp #'-'
    bne dispatch_skip_30
    jmp subtract
dispatch_skip_30:
    cmp #'.'
    bne dispatch_skip_32
    jmp show
dispatch_skip_32:
    cmp #'d'
    bne dispatch_skip_34
    jmp dup
dispatch_skip_34:
    cmp #'x'
    bne dispatch_skip_36
    jmp drop
dispatch_skip_36:
    cmp #'0'
    bcs error_skip_1
    jmp error
error_skip_1:
    cmp #':'
    bcc digit
    cmp #'A'
    bcs error_skip_2
    jmp error
error_skip_2:
    cmp #'G'
    bcc error_skip_3
    jmp error
error_skip_3:
    sec
    sbc #('A'-10)
    bra push
digit:
    sec
    sbc #'0'
push:
    ldy depth
    cpy #16
    bcc error_skip_4
    jmp error
error_skip_4:
    sta stack,y
    inc depth
    jmp read
add:
    ldy depth
    cpy #2
    bcs error_skip_5
    jmp error
error_skip_5:
    dey
    lda stack,y
    dey
    clc
    adc stack,y
    sta stack,y
    dec depth
    jmp read
subtract:
    ldy depth
    cpy #2
    bcs error_skip_6
    jmp error
error_skip_6:
    dey
    lda stack,y
    sta temp
    dey
    lda stack,y
    sec
    sbc temp
    sta stack,y
    dec depth
    jmp read
dup:
    ldy depth
    bne error_skip_7
    jmp error
error_skip_7:
    dey
    lda stack,y
    bra push
drop:
    lda depth
    bne error_skip_8
    jmp error
error_skip_8:
    dec depth
    jmp read
show:
    ldy depth
    bne error_skip_9
    jmp error
error_skip_9:
    dey
    lda stack,y
    sta temp
    dec depth
    lsr
    lsr
    lsr
    lsr
    jsr hexchar
    lda temp
    and #15
    jsr hexchar
    jsr newline
    jmp read
error:
    ldx #'?'
    GIZMO_CALL GIZMO_PUTCHAR
    jsr newline
    jmp read
done:
    jsr newline
    lda #0
    rts
hexchar:
    tay
    lda digits,y
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    rts
newline:
    ldx #13
    GIZMO_CALL GIZMO_PUTCHAR
    ldx #10
    GIZMO_CALL GIZMO_PUTCHAR
    rts
depth: .byte 0
temp: .byte 0
stack: .space 16,0
digits: .ascii "0123456789ABCDEF"
banner: .asciz "Stack language: 0-9 A-F + - d(dup) x(drop) .(print) Esc exits\r\n"
