.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    lda #0
    sta idx
next:
    ldy idx
    lda jobs,y
    cmp #$ff
    beq waitkey
    sta op
    jsr req
    sta $ffe4
    iny
    lda jobs,y
    sta count
    sta $ffe4
    iny
copy:
    lda count
    beq send
    lda jobs,y
    sta $ffe4
    iny
    dec count
    bra copy
send:
    sty idx
    jsr transact
    bcs failed
    jmp next
waitkey:
    GIZMO_CALL GIZMO_GETCHAR
    jsr req
    lda #GIZMO_GFX_MODE
    sta op
    sta $ffe4
    lda #1
    sta $ffe4
    lda #0
    sta $ffe4
    jsr transact
    bcs failed
    lda #<okmsg
    ldx #>okmsg
    jsr puts
    lda #0
    rts
failed:
    lda #<errmsg
    ldx #>errmsg
    jsr puts
    lda #0
    rts
; Send one job and require the matching worker acknowledgement.
; Poll budget is bounded. Shell output restores text on either outcome.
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
    cmp #4
    bcc bad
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
okmsg: .asciz "Graphics demo complete.\r\n"
errmsg: .asciz "Graphics unavailable or command failed. Use VGA gfx1.\r\n"
idx: .byte 0
op: .byte 0
count: .byte 0
idlo: .byte 0
idhi: .byte 0
ticks: .word 0
jobs:
    .byte 64,0,65,1,1,66,1,0,68,9,8,0,28,0,34,0
    .byte 70,0,8,68,9,46,0,28,0,34,0,70,0,9,68,9
    .byte 84,0,28,0,34,0,70,0,10,68,9,122,0,28,0,34
    .byte 0,70,0,11,68,9,160,0,28,0,34,0,70,0,12,68
    .byte 9,198,0,28,0,34,0,70,0,13,68,9,236,0,28,0
    .byte 34,0,70,0,14,68,9,18,1,28,0,34,0,70,0,15
    .byte 68,9,20,0,114,0,24,1,104,0,1,69,9,20,0,114
    .byte 0,43,1,217,0,15,69,9,43,1,114,0,20,0,217,0
    .byte 10,73,22,24,0,8,0,2,15,71,105,122,109,111,79,83
    .byte 32,71,114,97,112,104,105,99,115,73,31,40,0,145,0,1
    .byte 15,51,50,48,120,50,52,48,32,124,32,82,71,66,32,124
    .byte 32,49,54,32,99,111,108,111,114,115,73,29,40,0,165,0
    .byte 1,14,80,114,101,115,115,32,97,110,121,32,107,101,121,32
    .byte 116,111,32,114,101,116,117,114,110,72,0,255
