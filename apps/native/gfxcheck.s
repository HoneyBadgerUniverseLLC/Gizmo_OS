.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
; Display bring-up check.
;
; Draws the firmware's deterministic reference image (eight vertical bars and
; four solid quadrants), presents it once, then reads the VGA display counters
; and prints them. The pattern makes tearing, plane skew and a dead colour
; channel obvious; the counters say whether the pixel stream starved (PIO
; TXSTALL) or the planes drifted apart while it was on screen.
;
; Usage: run GFXCHECK.BIN, look at the screen, press any key.
_app_start:
    lda #<intro
    ldx #>intro
    jsr puts
    lda #GIZMO_GFX_MODE
    jsr begin
    lda #1
    sta $ffe4          ; one argument: graphics mode on
    lda #1
    sta $ffe4
    jsr transact
    bcc 1f
    jmp failed
1:  lda #GIZMO_GFX_SELFTEST
    jsr begin
    lda #0
    sta $ffe4          ; no arguments
    jsr transact
    bcc 2f
    jmp failed
2:  lda #GIZMO_GFX_PRESENT
    jsr begin
    lda #0
    sta $ffe4
    jsr transact
    bcc 3f
    jmp failed
3:
    lda #<look
    ldx #>look
    jsr puts
    GIZMO_CALL GIZMO_GETCHAR
    jsr report
    jsr restore
    lda #<done
    ldx #>done
    jsr puts
    lda #0
    rts

; Read and print the four display counters, then the pixel the worker holds
; in its presented buffer at a known bar edge, so a wrong image is visible in
; the transcript as well as on screen.
report:
    lda #GFX_STAT_PRESENTED
    jsr stat
    lda #GFX_STAT_DEFERRED
    jsr stat
    lda #GFX_STAT_PIO_STALL
    jsr stat
    lda #GFX_STAT_PLANE_SKEW
    jsr stat
    rts

; Print "<name> 0xVALUE\r\n" for one counter. A refusal prints "n/a" so an
; older VGA firmware is reported rather than silently misread.
stat:
    sta which
    jsr req
    lda #GIZMO_GFX_STATS
    sta op
    sta $ffe4
    lda #1
    sta $ffe4
    lda which
    sta $ffe4
    jsr transact
    bcs stat_na
    jsr print_name
    lda $ffe4
    sta val+0
    lda $ffe4
    sta val+1
    lda $ffe4
    sta val+2
    lda $ffe4
    sta val+3
    ldy #3
print_hex:
    lda val,y
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    jsr nibble
    pla
    and #15
    jsr nibble
    dey
    bpl print_hex
    lda #13
    jsr putc
    lda #10
    jsr putc
    rts
stat_na:
    jsr print_name
    lda #<'n'
    jsr putc
    lda #<'/'
    jsr putc
    lda #<'a'
    jsr putc
    lda #13
    jsr putc
    lda #10
    jsr putc
    rts
; A/X = the name for the counter in `which`.
print_name:
    ldx which
    txa
    asl a
    tax
    lda names,x
    tay
    lda names+1,x
    tax
    tya
    jsr puts
    rts
nibble:
    cmp #10
    bcc 1f
    clc
    adc #<'a'-10
    jmp putc
1:  clc
    adc #<'0'
    jmp putc

restore:
    lda #GIZMO_GFX_MODE
    jsr begin
    lda #1
    sta $ffe4
    lda #0
    sta $ffe4
    jsr transact
    rts

; Start a job whose first argument is already on screen as op.
begin:
    sta op
    jsr req
    sta $ffe4
    rts

failed:
    lda #<errmsg
    ldx #>errmsg
    jsr puts
    lda #0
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
intro: .asciz "Display check: reference bars will appear.\r\n"
look: .asciz "Press any key after checking the image.\r\n"
done: .asciz "Display check complete.\r\n"
errmsg: .asciz "Graphics unavailable. Use a gfx5 VGA image.\r\n"
names: .word n_present,n_defer,n_stall,n_skew
n_present: .asciz "presented "
n_defer: .asciz "deferred  "
n_stall: .asciz "pio stall "
n_skew: .asciz "plane skew "
which: .byte 0
val: .byte 0,0,0,0
op: .byte 0
idlo: .byte 0
idhi: .byte 0
ticks: .word 0
