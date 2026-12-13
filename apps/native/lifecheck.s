; Native, unattended VGA worker test. Scratch arena: $7F00-$7F14.
.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    cld
    lda #0
    sta position
next_job:
    ldx position
    lda jobs,x
    cmp #$ff
    beq passed
    sta op
    jsr req
    sta $ffe4
    inx
    lda jobs,x
    sta count
    sta $ffe4
    inx
send:
    lda count
    beq send_done
    lda jobs,x
    sta $ffe4
    inx
    dec count
    bra send
send_done:
    lda jobs,x
    sta count
    clc
    adc #4
    sta expected_len
    inx
    stx position
    jsr transact
    bcs failed
    ldx position
check:
    lda count
    beq check_done
    lda $ffe4
    cmp jobs,x
    bne failed
    inx
    dec count
    bra check
check_done:
    stx position
    jmp next_job
passed:
    lda #<ok
    ldx #>ok
    bra finish
failed:
    lda #<error
    ldx #>error
finish:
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

position: .byte 0
count: .byte 0
expected_len: .byte 0
op: .byte 0
idlo: .byte 0
idhi: .byte 0
ticks: .word 0
ok: .asciz "LIFECHECK PASS: VGA worker, two generations, exact grid and hashes\r\n"
error: .asciz "LIFECHECK FAIL\r\n"
jobs:
 .byte 10,0,9,1,128,128,0,0,1,0,7,3,7,7,0,127
 .byte 0,0,14,0,0,1,5,9,11,1,5,5,0,0,0,127
 .byte 16,127,1,0,12,3,0,0,0,4,0,0,0,83,183,240
 .byte 52,8,3,16,127,5,5,0,4,4,4,0,9,11,1,5
 .byte 5,0,0,16,127,0,127,1,0,12,3,0,0,0,4,0
 .byte 0,0,33,207,13,157,8,3,0,127,5,5,0,0,14,0
 .byte 0,255
