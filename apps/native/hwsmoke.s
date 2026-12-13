; Non-interactive native hardware regression. Check a multi-chunk RAM image.
.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    cld
    GIZMO_CALL GIZMO_GET_VERSION
    cmp #0
    bne failed
    cpx #1
    bne failed
    ldx #0
check:
    txa
    eor #$a5
    cmp pattern,x
    bne failed
    eor #$ff
    cmp pattern+256,x
    bne failed
    eor #$3c
    cmp pattern+512,x
    bne failed
    inx
    bne check
    lda #<ok
    sta $20
    lda #>ok
    bra output
failed:
    lda #<bad
    sta $20
    lda #>bad
output:
    sta $21
    ldy #0
1:  lda ($20),y
    beq 2f
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra 1b
2:  rts
ok: .asciz "HWSMOKE PASS: ABI 1.0 and 768 pattern bytes\r\n"
bad: .asciz "HWSMOKE FAIL\r\n"
pattern:
.set i,0
.rept 256
.byte i ^ $a5
.set i,i+1
.endr
.set i,0
.rept 256
.byte i ^ $5a
.set i,i+1
.endr
.set i,0
.rept 256
.byte i ^ $66
.set i,i+1
.endr
