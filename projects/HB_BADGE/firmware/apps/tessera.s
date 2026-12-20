; SPDX-License-Identifier: MIT
; Copyright (c) 2026 Honey Badger Universe LLC
; Engine from TesseraGrid_KIMUno 65338d9, adapted from 64tass to ca65.
; See LICENSE-TESSERAGRID-MIT. Serial adapter uses HB_BADGE putc/getbyte.
tessera_entry:
.scope tessera
board    = $20
nextbuf  = $60
gen      = $a0
row      = $a1
rule     = $a2       ; 0 Conway, $80 HighLife
base     = $a3
col      = $a4
left     = $a5
right    = $a6
up       = $a7
down     = $a8
count    = $a9
scanbase = $aa
key      = $ab
seedpos  = $ac

    cld
    ldx #0
title_loop:
    lda title,x
    beq title_done
    jsr out_preserve_x
    inx
    bne title_loop
title_done:
    jsr init
app_loop:
    jsr print_board
input_loop:
    jsr getbyte
    and #$7f
    cmp #'Q'
    beq quit
    cmp #'q'
    beq quit
    cmp #'0'
    bcc input_loop
    cmp #'9'+1
    bcc digit
    and #$df
    cmp #'A'
    bcc input_loop
    cmp #'F'+1
    bcs input_loop
    sec
    sbc #'A'-10
    bne run_command
digit:
    sec
    sbc #'0'
run_command:
    jsr command
    bra app_loop
quit:
    rts
title: .byte "TesseraGrid",0

init:
    lda #0
    sta rule
    sta row
    ldx #0
    jmp load_pattern

; A = keypad code 0..15, also serial commands.
command:
    cmp #8
    bcc toggle
    beq step
    cmp #9
    beq nextrow
    cmp #10
    beq prevrow
    cmp #11
    beq glider
    cmp #12
    beq blinker
    cmp #13
    beq block
    cmp #14
    beq clear
    lda rule
    eor #$80
    sta rule
    rts
toggle:
    sta col
    lda row
    asl a
    asl a
    asl a
    ora col
    tax
    lda board,x
    eor #1
    sta board,x
    rts
nextrow:
    lda row
    clc
    adc #1
    bne saverow
prevrow:
    lda row
    sec
    sbc #1
saverow:
    and #7
    sta row
    rts
glider:
    ldx #0
    beq load_pattern
blinker:
    ldx #6
    bne load_pattern
block:
    ldx #10
load_pattern:
    stx seedpos
    jsr clear
    ldx seedpos
seedloop:
    lda patterns,x
    bmi done
    tay
    lda #1
    sta board,y
    inx
    bne seedloop
done:
    rts
clear:
    lda #0
    sta gen
    ldx #63
clearloop:
    sta board,x
    sta nextbuf,x
    dex
    bpl clearloop
    rts
patterns:
    .byte 10,19,25,26,27,$ff ; glider
    .byte 26,27,28,$ff       ; blinker
    .byte 27,28,35,36,$ff    ; block

; All 64 cells read the unchanged current board. Count 3 rows of 3
; (including self), subtract self, then apply the selected rule.
step:
    ldx #0
cell:
    txa
    and #7
    sta col
    clc
    adc #7
    and #7
    sta left
    lda col
    clc
    adc #1
    and #7
    sta right
    txa
    and #$38
    sta base
    sec
    sbc #8
    and #$3f
    sta up
    lda base
    clc
    adc #8
    and #$3f
    sta down
    lda #0
    sta count
    lda up
    jsr countrow
    lda base
    jsr countrow
    lda down
    jsr countrow
    lda count
    sec
    sbc board,x
    cmp #3
    beq alive
    cmp #2
    beq unchanged
    cmp #6
    bne dead
    bit rule
    bpl dead
    lda board,x
    bne dead
alive:
    lda #1
    bne storecell
unchanged:
    lda board,x
    jmp storecell
dead:
    lda #0
storecell:
    sta nextbuf,x
    inx
    cpx #64
    bne cell
    ldx #63
copyloop:
    lda nextbuf,x
    sta board,x
    dex
    bpl copyloop
    inc gen
    rts
countrow:
    sta scanbase
    ora left
    tay
    lda board,y
    clc
    adc count
    sta count
    lda scanbase
    ora col
    tay
    lda board,y
    clc
    adc count
    sta count
    lda scanbase
    ora right
    tay
    lda board,y
    clc
    adc count
    sta count
    rts


; Badge-specific terminal adapter; putc clobbers X/Y.
print_board:
    jsr newline
    lda gen
    jsr print_hex
    lda #' '
    jsr putc
    lda row
    ora rule
    jsr print_hex
    jsr newline
    ldx #0
printcell:
    lda board,x
    beq dot
    lda #'#'
    bne emit
dot:
    lda #'.'
emit:
    jsr out_preserve_x
    inx
    txa
    and #7
    bne printcell
    jsr newline_x
    cpx #64
    bne printcell
    rts
newline_x:
    phx
    jsr newline
    plx
    rts
newline:
    lda #13
    jsr putc
    lda #10
    jmp putc
out_preserve_x:
    phx
    jsr putc
    plx
    rts
print_hex:
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    jsr print_nibble
    pla
    and #15
print_nibble:
    cmp #10
    bcc hex_digit
    clc
    adc #7
hex_digit:
    clc
    adc #'0'
    jmp putc
.endscope
