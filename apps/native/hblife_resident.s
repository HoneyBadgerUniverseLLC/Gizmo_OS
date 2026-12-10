; Resident two-row Life stripe worker. Eight hex digits per job; q exits.
; Uses the actual VGA core worker; scratch $7F00/$7F20. No storage writes.
.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    cld
    lda #0
    sta jobs
next_job:
    lda #<ready
    ldx #>ready
    jsr puts
    lda #0
    sta index
read_job:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #'q'
    beq quit
    cmp #27
    beq quit
    cmp #3
    beq quit
    jsr nibble
    bcs fail_input
    asl a
    asl a
    asl a
    asl a
    sta high
    GIZMO_CALL GIZMO_GETCHAR
    cmp #'q'
    beq quit
    cmp #27
    beq quit
    cmp #3
    beq quit
    jsr nibble
    bcs fail_input
    ora high
    ldx index
    sta input,x
    inc index
    lda index
    cmp #4
    bne read_job
    jsr stripe
    inc jobs
    lda jobs
    cmp #16
    bne next_job
quit:
    lda #<bye
    ldx #>bye
    jsr puts
    lda #0
    rts
fail_input:
    jmp fail
nibble:
    cmp #'0'
    bcc invalid
    cmp #'9'+1
    bcc decimal
    cmp #'a'
    bcc invalid
    cmp #'f'+1
    bcs invalid
    sec
    sbc #'a'-10
    clc
    rts
decimal:
    sec
    sbc #'0'
    clc
    rts
invalid:
    sec
    rts
stripe:
    jsr req
    lda #GIZMO_CP_RAM_WRITE
    sta op
    sta $ffe4
    lda #4+2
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
    cpx #4
    bne copy
    lda #5
    sta expected_len
    jsr transact
    bcc 1f
    jmp stripe_fail
1:
    lda $ffe4
    cmp #4
    beq 1f
    jmp stripe_fail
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
    jmp stripe_fail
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
    lda #2
    sta $ffe4
    lda #2+4
    sta expected_len
    jsr transact
    bcc 1f
    jmp stripe_fail
1:
    ldx #0
read:
    lda $ffe4
    sta output,x
    inx
    cpx #2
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
    cpx #2
    bne print
    lda #13
    jsr putc
    lda #10
    jsr putc
    rts
emit:
    stx saved_x
    jsr putc
    ldx saved_x
    rts
stripe_fail:
    pla
    pla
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


jobs: .byte 0
index: .byte 0
high: .byte 0
ready: .asciz "HBREADY\r\n"
bye: .asciz "HBBYE\r\n"
saved_x: .byte 0
expected_len: .byte 0
op: .byte 0
idlo: .byte 0
idhi: .byte 0
ticks: .word 0
label: .asciz "HBLIFE "
error: .asciz "HBLIFE FAIL\r\n"
digits: .ascii "0123456789abcdef"
life_args: .byte 1,8,4,0,0,0,$7f,$20,$7f,1,0
input:
    .space 4,0
output: .space 2,0
