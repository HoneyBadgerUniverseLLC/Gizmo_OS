.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    lda #$50
    jsr cmd
    bne failed
    lda #<intro
    ldx #>intro
    jsr puts
    ldy #0
send_note:
    jsr req
    ldx #15
copy:
    lda notes,y
    sta $ffe4
    iny
    dex
    bne copy
    lda #$51
    jsr cmd
    bne failed
    cpy #45
    bne send_note
    GIZMO_CALL GIZMO_GETCHAR
    lda #$52
    jsr cmd
    lda #0
    rts
failed:
    lda #$52
    jsr cmd
    lda #<error
    ldx #>error
    jsr puts
    lda #0
    rts
req:
    lda #1
    sta $ffe5
    lda #0
    sta $ffe6
    lda #$f0
    sta $ffe7
    rts
cmd:
    sta $ffe3
1:  lda $ffe3
    bmi 1b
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
intro: .asciz "GizmoOS stereo sound test\r\nListen for a short three-voice chord. Any key stops.\r\n"
error: .asciz "Audio unavailable or command failed.\r\n"
notes:
    .byte 14,0,1,250,253,3,0,120,48,8,7,30,0,44,1,14,1,1,156,7,5,0,100,128,8,7,30,0,44,1,14,2,1,59,251,5,0,120,208,8,7,30,0,44,1
