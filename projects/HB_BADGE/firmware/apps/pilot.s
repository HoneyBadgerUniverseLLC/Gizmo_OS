; SPDX-License-Identifier: GPL-3.0-only
; Copyright 2026 James Temple.
; HB PILOT port from Neo_OS b56417d apps/pilot.asm (HB_PILOT 68caef1).
; Original legacy MIT grants preserved; see LICENSE-PILOT-LEGACY and NOTICE-NEO-PORTS.md.
; Badge-specific ROM placement, RAM allocation and serial interface.
pilot_entry:
.scope pilot
ptr = $20
strp = $22
seed = $30
random_bound = $31
saved_y = $32
count = $33
line_pc = $34
length = $35
cancelled = $36
overflow = $37
last_cr = $38
matched = $39
target = $3a
opcode = $3b
temp = $3c
oper = $3d
leftval = $3e
rightval = $3f
result = $40
depth = $41
budget = $42
vars = $50
returns = $70
input = $0200
answer = $0240
program = $0400
strings = $0a00
    cld
    stz count
    stz last_cr
    lda #<banner
    ldx #>banner
    jsr puts
editor:
    lda #<prompt
    ldx #>prompt
    jsr puts
    jsr readline
    lda cancelled
    beq skip_1
    jmp quit
skip_1:
    lda overflow
    beq skip_2
    jmp line_error
skip_2:
    lda length
    bne skip_3
    jmp editor
skip_3:
    lda input
    cmp #$2f
    beq command
    lda count
    cmp #24
    bcc append
    lda #<fullmsg
    ldx #>fullmsg
    jsr puts
    jmp editor
append:
    lda count
    jsr address
    ldy #0
copy:
    lda input,y
    sta (ptr),y
    beq copied
    iny
    bra copy
copied:
    inc count
    jmp editor
command:
    lda input+1
    cmp #$52
    bne skip_4
    jmp run
skip_4:
    cmp #$4c
    beq list
    cmp #$4e
    beq clear
    cmp #$44
    beq drop
    cmp #$51
    bne skip_5
    jmp quit
skip_5:
    lda #<helpmsg
    ldx #>helpmsg
    jsr puts
    jmp editor
clear:
    stz count
    jmp editor
drop:
    lda count
    bne skip_6
    jmp editor
skip_6:
    dec count
    jmp editor
list:
    stz line_pc
listloop:
    lda line_pc
    cmp count
    bcc skip_7
    jmp editor
skip_7:
    jsr address
    jsr printptr
    jsr newline
    inc line_pc
    bra listloop
run:
    stz line_pc
    stz matched
    stz answer
    stz depth
    lda #165
    sta seed
    ldx #0
    lda #0
initstr:
    sta strings,x
    sta strings+256,x
    inx
    bne initstr
    stz budget
    lda #16
    sta budget+1
    ldx #25
    lda #0
initvars:
    sta vars,x
    dex
    bpl initvars
execute:
    lda budget
    bne tick
    lda budget+1
    bne skip_8
    jmp limit_error
skip_8:
    dec budget+1
tick:
    dec budget
    lda line_pc
    cmp count
    bcc skip_9
    jmp finished
skip_9:
    jsr address
    inc line_pc
    ldy #0
    lda (ptr),y
    cmp #$25
    bne dispatch
    iny
    iny
    lda (ptr),y
    cmp #$3a
    beq skip_10
    jmp bad
skip_10:
    iny
    lda (ptr),y
    beq execute
dispatch:
    sta opcode
    iny
    lda (ptr),y
    cmp #$3a
    beq skip_11
    jmp bad
skip_11:
    iny
    lda opcode
    cmp #$54
    bne skip_12
    jmp type
skip_12:
    cmp #$41
    bne skip_13
    jmp accept
skip_13:
    cmp #$4d
    bne skip_14
    jmp match
skip_14:
    cmp #$59
    bne skip_15
    jmp yes
skip_15:
    cmp #$4e
    bne skip_16
    jmp no
skip_16:
    cmp #$4a
    bne skip_17
    jmp jump
skip_17:
    cmp #$55
    bne skip_18
    jmp use
skip_18:
    cmp #$52
    bne skip_19
    jmp ret
skip_19:
    cmp #$5a
    bne skip_20
    jmp zero_var
skip_20:
    cmp #$42
    bne skip_21
    jmp bump
skip_21:
    cmp #$43
    bne skip_22
    jmp compute
skip_22:
    cmp #$58
    bne skip_23
    jmp compare_num
skip_23:
    cmp #$51
    bne skip_24
    jmp random_num
skip_24:
    cmp #$45
    bne skip_25
    jmp finished
skip_25:
    jmp bad
type:
    lda (ptr),y
    beq typed
    cmp #$23
    beq number
    cmp #$24
    bne skip_26
    jmp string_out
skip_26:
    tax
    jsr badge_putx
    iny
    bra type
number:
    iny
    lda (ptr),y
    jsr var_index
    bcc skip_27
    jmp bad
skip_27:
    lda vars,x
    jsr print_bcd
    iny
    bra type
string_out:
    iny
    lda (ptr),y
    jsr var_index
    bcc skip_28
    jmp bad
skip_28:
    iny
    sty saved_y
    jsr str_ptr
    ldy #0
str_print:
    lda (strp),y
    beq str_print_done
    tax
    jsr badge_putx
    iny
    cpy #14
    bcc str_print
str_print_done:
    ldy saved_y
    jmp type
typed:
    jsr newline
    jmp execute
accept:
    lda (ptr),y
    bne skip_29
    jmp plain
skip_29:
    cmp #$24
    bne skip_30
    jmp string_in
skip_30:
    cmp #$23
    beq skip_31
    jmp bad
skip_31:
    iny
    lda (ptr),y
    jsr var_index
    bcc skip_32
    jmp bad
skip_32:
    stx target
    jsr read_input
    lda length
    cmp #1
    beq one
    cmp #2
    beq skip_33
    jmp bad
skip_33:
    lda input
    jsr digit
    bcc skip_34
    jmp bad
skip_34:
    asl a
    asl a
    asl a
    asl a
    sta temp
    lda input+1
    bra lastdigit
one:
    stz temp
    lda input
lastdigit:
    jsr digit
    bcc skip_35
    jmp bad
skip_35:
    ora temp
    ldx target
    sta vars,x
    jmp execute
string_in:
    iny
    lda (ptr),y
    jsr var_index
    bcc skip_36
    jmp bad
skip_36:
    stx target
    jsr read_input
    ldx target
    jsr str_ptr
    ldy #0
str_copy:
    lda input,y
    beq str_done
    sta (strp),y
    iny
    cpy #14
    bcc str_copy
str_done:
    lda #0
    sta (strp),y
    jmp execute
; X -> 16-byte slot, separate pointer from source.
str_ptr:
    txa
    and #15
    asl a
    asl a
    asl a
    asl a
    sta strp
    txa
    lsr a
    lsr a
    lsr a
    lsr a
    clc
    adc #>strings
    sta strp+1
    rts
plain:
    jsr read_input
    ldy #0
answercopy:
    lda input,y
    beq answerdone
    sta answer,y
    iny
    cpy #48
    bcc answercopy
answerdone:
    lda #0
    sta answer,y
    jmp execute
read_input:
    lda #<inputprompt
    ldx #>inputprompt
    jsr puts
    jsr readline
    lda cancelled
    ora overflow
    beq input_ok
    pla
    pla
    jmp finished
input_ok:
    rts
match:
    stz matched
    ldx #0
matchloop:
    lda (ptr),y
    beq matchend
    cmp #$2c
    beq matchend
    cmp answer,x
    bne mismatch
    inx
    iny
    bra matchloop
matchend:
    cpx #0
    beq mismatch
    lda #1
    sta matched
    jmp execute
mismatch:
    lda (ptr),y
    bne skip_37
    jmp execute
skip_37:
    iny
    cmp #$2c
    bne mismatch
    ldx #0
    bra matchloop
yes:
    lda matched
    bne skip_38
    jmp execute
skip_38:
    bra conditional
no:
    lda matched
    beq skip_39
    jmp execute
skip_39:
conditional:
    lda (ptr),y
    jmp dispatch
use:
    ldx depth
    cpx #16
    bcc skip_40
    jmp bad
skip_40:
    lda line_pc
    sta returns,x
    inc depth
jump:
    lda (ptr),y
    sta target
    stz line_pc
seek:
    lda line_pc
    cmp count
    bcc skip_41
    jmp bad
skip_41:
    jsr address
    ldy #0
    lda (ptr),y
    cmp #$25
    bne nextlabel
    iny
    lda (ptr),y
    cmp target
    bne skip_42
    jmp execute
skip_42:
nextlabel:
    inc line_pc
    bra seek
ret:
    lda depth
    bne skip_43
    jmp bad
skip_43:
    dec depth
    ldx depth
    lda returns,x
    sta line_pc
    jmp execute
zero_var:
    lda (ptr),y
    jsr var_index
    bcc skip_44
    jmp bad
skip_44:
    stz vars,x
    jmp execute
bump:
    lda (ptr),y
    jsr var_index
    bcc skip_45
    jmp bad
skip_45:
    sed
    clc
    lda vars,x
    adc #1
    sta vars,x
    cld
    jmp execute
compute:
    lda (ptr),y
    jsr var_index
    bcc skip_46
    jmp bad
skip_46:
    stx target
    iny
    lda (ptr),y
    cmp #$3d
    beq skip_47
    jmp bad
skip_47:
    iny
    jsr operand
    bcc skip_48
    jmp bad
skip_48:
    sta leftval
    lda (ptr),y
    beq saveleft
    sta oper
    iny
    jsr operand
    bcc skip_49
    jmp bad
skip_49:
    sta rightval
    lda (ptr),y
    beq skip_50
    jmp bad
skip_50:
    lda oper
    cmp #$2b
    beq addition
    cmp #$2d
    beq subtraction
    cmp #$2a
    beq multiply
    cmp #$2f
    beq divide
    jmp bad
saveleft:
    lda leftval
    bra store
addition:
    sed
    clc
    lda leftval
    adc rightval
    bra store
subtraction:
    sed
    sec
    lda leftval
    sbc rightval
    bra store
multiply:
    stz result
    sed
mul_loop:
    lda rightval
    beq mul_done
    sec
    sbc #1
    sta rightval
    clc
    lda result
    adc leftval
    sta result
    bra mul_loop
mul_done:
    lda result
    bra store
divide:
    lda rightval
    bne skip_51
    jmp divzero
skip_51:
    stz result
    sed
div_loop:
    lda leftval
    cmp rightval
    bcc div_done
    sec
    sbc rightval
    sta leftval
    clc
    lda result
    adc #1
    sta result
    bra div_loop
div_done:
    lda result
store:
    cld
    ldx target
    sta vars,x
    jmp execute
random_num:
    lda (ptr),y
    jsr digit
    bcc skip_52
    jmp bad
skip_52:
    sta temp
    asl a
    asl a
    clc
    adc temp
    asl a
    sta temp
    iny
    lda (ptr),y
    jsr digit
    bcc skip_53
    jmp bad
skip_53:
    clc
    adc temp
    bne skip_54
    jmp bad
skip_54:
    sta random_bound
    iny
    lda (ptr),y
    beq skip_55
    jmp bad
skip_55:
random_sample:
    lda seed
    lsr a
    bcc random_store
    eor #$b8
random_store:
    sta seed
    cmp random_bound
    bcc random_accept
    beq random_accept
    bra random_sample
random_accept:
    tax
    dex
    lda #0
    sed
random_convert:
    cpx #0
    beq random_done
    clc
    adc #1
    dex
    bra random_convert
random_done:
    cld
    sta vars+25
    jmp execute
compare_num:
    jsr operand
    bcc skip_56
    jmp bad
skip_56:
    sta leftval
    lda (ptr),y
    sta oper
    iny
    jsr operand
    bcc skip_57
    jmp bad
skip_57:
    sta rightval
    lda (ptr),y
    beq skip_58
    jmp bad
skip_58:
    stz matched
    lda oper
    cmp #$3d
    beq eq
    cmp #$3c
    beq lt
    cmp #$3e
    beq gt
    jmp bad
eq:
    lda leftval
    cmp rightval
    beq true
    jmp execute
lt:
    lda leftval
    cmp rightval
    bcc true
    jmp execute
gt:
    lda leftval
    cmp rightval
    beq false
    bcs true
false:
    jmp execute
true:
    inc matched
    jmp execute
; Read one uppercase variable or one/two decimal digits; Y advances.
operand:
    lda (ptr),y
    jsr var_index
    bcs op_digit
    lda vars,x
    iny
    clc
    rts
op_digit:
    lda (ptr),y
    jsr digit
    bcs invalid
    sta temp
    iny
    lda (ptr),y
    jsr digit
    bcs single
    pha
    lda temp
    asl a
    asl a
    asl a
    asl a
    sta temp
    pla
    ora temp
    iny
    clc
    rts
single:
    lda temp
    clc
    rts
var_index:
    cmp #$41
    bcc invalid
    cmp #$5a+1
    bcs invalid
    sec
    sbc #$41
    tax
    clc
    rts
digit:
    cmp #$30
    bcc invalid
    cmp #$39+1
    bcs invalid
    sec
    sbc #$30
    clc
    rts
invalid:
    sec
    rts
finished:
    lda #<endmsg
    ldx #>endmsg
    jsr puts
    jmp editor
bad:
    cld
    lda #<errormsg
    ldx #>errormsg
    jsr puts
    jmp editor
line_error:
    lda #<longmsg
    ldx #>longmsg
    jsr puts
    jmp editor
limit_error:
    lda #<limitmsg
    ldx #>limitmsg
    jsr puts
    jmp editor
divzero:
    lda #<zeromsg
    ldx #>zeromsg
    jsr puts
    jmp editor
quit:
    cld
    lda #0
    rts
; 24 * 64 bytes, page-aligned source buffer.
address:
    sta temp
    and #3
    asl a
    asl a
    asl a
    asl a
    asl a
    asl a
    sta ptr
    lda temp
    lsr a
    lsr a
    clc
    adc #>program
    sta ptr+1
    rts
readline:
    stz length
    stz cancelled
    stz overflow
read:
    jsr badge_get
    cmp #10
    bne not_lf
    ldx last_cr
    stz last_cr
    bne read
    bra submit
not_lf:
    stz last_cr
    cmp #27
    beq cancel
    cmp #3
    beq cancel
    cmp #13
    beq cr
    cmp #8
    beq erase
    cmp #127
    beq erase
    cmp #32
    bcc read
    cmp #127
    bcs read
    ldy length
    cpy #63
    bcs over
    sta input,y
    inc length
    tax
    jsr badge_putx
    bra read
over:
    lda #1
    sta overflow
    bra read
erase:
    lda overflow
    bne read
    lda length
    beq read
    dec length
    ldx #8
    jsr badge_putx
    ldx #32
    jsr badge_putx
    ldx #8
    jsr badge_putx
    bra read
cancel:
    inc cancelled
    bra submit
cr:
    inc last_cr
submit:
    ldy length
    lda #0
    sta input,y
    jsr newline
    rts
puts:
    sta ptr
    stx ptr+1
printptr:
    ldy #0
pnext:
    lda (ptr),y
    beq pdone
    tax
    jsr badge_putx
    iny
    bne pnext
pdone:
    rts
newline:
    ldx #13
    jsr badge_putx
    ldx #10
    jsr badge_putx
    rts
print_bcd:
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    clc
    adc #$30
    tax
    jsr badge_putx
    pla
    and #15
    clc
    adc #$30
    tax
    jsr badge_putx
    rts
banner: .byte "Honey Badger PILOT / HB_BADGE 1.0",13,10,"Enter source lines. /RUN /LIST /NEW /DROP /QUIT",13,10,0
prompt: .byte 80,73,76,79,84,62,32,0
inputprompt: .byte 63,32,0
fullmsg: .byte 80,114,111,103,114,97,109,32,102,117,108,108,32,40,50,52,32,108,105,110,101,115,41,46,13,10,0
helpmsg: .byte 67,111,109,109,97,110,100,115,58,32,47,82,85,78,32,47,76,73,83,84,32,47,78,69,87,32,47,68,82,79,80,32,47,81,85,73,84,13,10,0
endmsg: .byte 91,69,78,68,93,13,10,0
errormsg: .byte 91,80,73,76,79,84,32,69,82,82,79,82,93,13,10,0
longmsg: .byte 91,76,73,78,69,32,84,79,79,32,76,79,78,71,93,13,10,0
limitmsg: .byte 91,83,84,69,80,32,76,73,77,73,84,93,13,10,0
zeromsg: .byte 68,73,86,73,83,73,79,78,32,66,89,32,90,69,82,79,13,10,0

; Preserve application registers and flags, like the source console ABI.
badge_putx:
    php
    pha
    phx
    phy
    txa
    jsr putc
    ply
    plx
    pla
    plp
    rts
badge_get:
    phx
    phy
    jsr getbyte
    ply
    plx
    ora #0
    rts
.endscope
