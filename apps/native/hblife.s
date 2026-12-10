; Build template for a bounded packed Life stripe, with one halo row at each end.
; Uses the actual VGA core worker; scratch $7F00/$7F20. No storage writes.
.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    cld
    jsr req
    lda #GIZMO_CP_RAM_WRITE
    sta op
    sta $ffe4
    lda #HB_HEIGHT+2
    sta $ffe4
    lda #0
    sta $ffe4
    lda #$7f
    sta $ffe4
    ldx #0
copy:
    lda input,x
    sta $ffe4
    inx
    cpx #HB_HEIGHT
    bne copy
    lda #5
    sta expected_len
    jsr transact
    bcc 1f
    jmp fail
1:
    lda $ffe4
    cmp #HB_HEIGHT
    beq 1f
    jmp fail
1:
    jsr req
    lda #GIZMO_CP_LIFESTEP
    sta op
    sta $ffe4
    lda #11
    sta $ffe4
    ldx #0
args:
    lda life_args,x
    sta $ffe4
    inx
    cpx #11
    bne args
    lda #16
    sta expected_len
    jsr transact
    bcc 1f
    jmp fail
1:
    jsr req
    lda #GIZMO_CP_RAM_READ
    sta op
    sta $ffe4
    lda #3
    sta $ffe4
    lda #$21
    sta $ffe4
    lda #$7f
    sta $ffe4
    lda #HB_COUNT
    sta $ffe4
    lda #HB_COUNT+4
    sta expected_len
    jsr transact
    bcc 1f
    jmp fail
1:
    ldx #0
read:
    lda $ffe4
    sta output,x
    inx
    cpx #HB_COUNT
    bne read
    lda #<label
    ldx #>label
    jsr puts
    ldx #0
print:
    lda output,x
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    tay
    lda digits,y
    jsr emit
    pla
    and #15
    tay
    lda digits,y
    jsr emit
    inx
    cpx #HB_COUNT
    bne print
    lda #13
    jsr putc
    lda #10
    jsr putc
    lda #0
    rts
emit:
    stx saved_x
    jsr putc
    ldx saved_x
    rts
fail:
    lda #<error
    ldx #>error
    jsr puts
    lda #0
    rts
transact:
    lda #GIZMO_CP_SUBMIT
    jsr cmd
    bne bad
    jsr resp
    lda $ffe4
    cmp #2
    bne bad
    lda $ffe4
    sta idlo
    lda $ffe4
    sta idhi
    lda #0
    sta ticks
    lda #$ff
    sta ticks+1
poll:
    lda #GIZMO_CP_FETCH
    jsr cmd
    beq ack
    cmp #GIZMO_CP_WAIT
    bne bad
    dec ticks
    bne poll
    dec ticks+1
    bne poll
bad:
    sec
    rts
ack:
    jsr resp
    lda $ffe4
    cmp expected_len
    bne bad
    lda $ffe4
    cmp idlo
    bne bad
    lda $ffe4
    cmp idhi
    bne bad
    lda $ffe4
    cmp op
    bne bad
    lda $ffe4
    bne bad
    clc
    rts
cmd:
    sta $ffe3
1:  lda $ffe3
    bmi 1b
    rts
req:
    pha
    lda #1
    sta $ffe5
    lda #0
    sta $ffe6
    lda #$f0
    sta $ffe7
    pla
    rts
resp:
    lda #1
    sta $ffe5
    lda #0
    sta $ffe6
    lda #$f1
    sta $ffe7
    rts
putc:
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    rts
puts:
    sta $20
    stx $21
    ldy #0
1:  lda ($20),y
    beq 2f
    jsr putc
    iny
    bne 1b
2:  rts


saved_x: .byte 0
expected_len: .byte 0
op: .byte 0
idlo: .byte 0
idhi: .byte 0
ticks: .word 0
label: .asciz "HBLIFE "
error: .asciz "HBLIFE FAIL\r\n"
digits: .ascii "0123456789abcdef"
life_args: .byte 1,8,HB_HEIGHT,0,0,0,$7f,$20,$7f,1,0
input:
    ; HB_LIFE_INPUT
output: .space HB_COUNT,0
