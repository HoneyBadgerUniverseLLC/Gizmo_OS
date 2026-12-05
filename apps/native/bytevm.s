.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
.macro SAY msg
    lda #<\msg
    ldx #>\msg
    jsr puts
.endm
.macro OUT ch
    ldx #\ch
    GIZMO_CALL GIZMO_PUTCHAR
.endm
.macro QUIT
    cmp #3
    bne 1f
    jmp exit
1:  cmp #27
    bne 1f
    jmp exit
1:
.endm
_app_start:
    SAY intro
new:
    lda #0
    sta length
    sta depth
    SAY prompt
input:
    jsr get
    QUIT
    cmp #13
    bne 1f
    jmp execute
1:
    cmp #8
    bne 1f
    jmp erase
1:
    cmp #32
    bcs 1f
    jmp input
1:
    cmp #127
    bcc 1f
    jmp input
1:
    ldy length
    cpy #80
    bne 1f
    jmp input
1:
    sta program,y
    inc length
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    jmp input
erase:
    lda length
    bne 1f
    jmp input
1:
    dec length
    OUT 8
    OUT 32
    OUT 8
    jmp input
execute:
    jsr newline
    lda #0
    sta iptr
step:
    ldy iptr
    cpy length
    bne 1f
    jmp new
1:
    inc iptr
    lda program,y
    cmp #' '
    bne 1f
    jmp step
1:
    cmp #'.'
    bne 1f
    jmp print
1:
    cmp #'+'
    bne 1f
    jmp add
1:
    cmp #'-'
    bne 1f
    jmp sub
1:
    cmp #'*'
    bne 1f
    jmp mul
1:
    cmp #':'
    bne 1f
    jmp duplicate
1:
    cmp #'!'
    bne 1f
    jmp drop
1:
    cmp #'0'
    bcs 1f
    jmp error
1:
    cmp #':'
    bcs 1f
    jmp number
1:
    and #$df
    cmp #'A'
    bcs 1f
    jmp error
1:
    cmp #'G'
    bcc 1f
    jmp error
1:
    sec
    sbc #('A'-10)
    jmp push
number:
    sec
    sbc #'0'
push:
    ldx depth
    cpx #16
    bcc 1f
    jmp error
1:
    sta stack,x
    inc depth
    jmp step
print:
    ldx depth
    bne 1f
    jmp error
1:
    dec depth
    lda stack-1,x
    jsr hex
    jsr newline
    jmp step
duplicate:
    ldx depth
    bne 1f
    jmp error
1:
    lda stack-1,x
    jmp push
drop:
    lda depth
    bne 1f
    jmp error
1:
    dec depth
    jmp step
add:
    ldx depth
    cpx #2
    bcs 1f
    jmp error
1:
    lda stack-2,x
    clc
    adc stack-1,x
    jmp combine
sub:
    ldx depth
    cpx #2
    bcs 1f
    jmp error
1:
    lda stack-2,x
    sec
    sbc stack-1,x
    jmp combine
mul:
    ldx depth
    cpx #2
    bcs 1f
    jmp error
1:
    lda stack-1,x
    sta factor
    lda #0
    ldy factor
    bne 1f
    jmp combine
1:
multiply:
    clc
    adc stack-2,x
    dey
    beq 1f
    jmp multiply
1:
combine:
    sta stack-2,x
    dec depth
    jmp step
error:
    SAY bad
    jmp new
intro: .asciz "ByteVM: interpreted hex stack language; 8-bit wrap.\r\n"
prompt: .asciz "VM> "
bad: .asciz "Invalid token or stack range.\r\n"
length: .byte 0
depth: .byte 0
iptr: .byte 0
factor: .byte 0
program: .space 80,0
stack: .space 16,0

exit:
    jsr newline
    lda #0
    rts
newline:
    OUT 13
    OUT 10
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
get:
    GIZMO_CALL GIZMO_GETCHAR
    rts
hex:
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    jsr nib
    pla
    and #15
nib:
    tay
    ldx digits,y
    GIZMO_CALL GIZMO_PUTCHAR
    rts
digits: .ascii "0123456789ABCDEF"
