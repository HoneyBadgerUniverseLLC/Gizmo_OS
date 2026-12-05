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
.macro CMD n
    lda #\n
    jsr command
.endm
.macro JNE dst
    beq 1f
    jmp \dst
1:
.endm
.macro JEQ dst
    bne 1f
    jmp \dst
1:
.endm
.macro JCS dst
    bcc 1f
    jmp \dst
1:
.endm
.macro JCC dst
    bcs 1f
    jmp \dst
1:
.endm
_app_start:
    jsr wipe
    SAY intro
    CMD $36
    SAY clockmsg
    lda #10
    sta limit
    jsr line
    JCS done
    lda length
    cmp #10
    JNE bad_clock
    jsr req
    lda #10
    sta $ffe4
    ldy #0
clock_copy:
    lda buffer,y
    sta $ffe4
    iny
    cpy #10
    bne clock_copy
    CMD $38
    JNE error
    SAY hostmsg
    lda #63
    sta limit
    jsr line
    JCS done
    lda length
    JEQ done
    jsr stash
    lda #3
    sta length
    lda #'4'
    sta buffer
    sta buffer+1
    lda #'3'
    sta buffer+2
    jsr pack_two
    CMD $39
    JNE error
    SAY connecting
    jsr budget_init
wait_connection:
    jsr check_abort
    JCS done
    CMD $37
    JEQ build_request
    cmp #17
    JNE error
    jsr tick
    JCS timeout
    jmp wait_connection
build_request:
    jsr req
    lda len1
    clc
    adc #request_prefix_end-request_prefix+request_suffix_end-request_suffix
    sta $ffe4
    ldy #0
prefix:
    lda request_prefix,y
    sta $ffe4
    iny
    cpy #request_prefix_end-request_prefix
    bne prefix
    ldy #0
host:
    lda first,y
    sta $ffe4
    iny
    cpy len1
    bne host
    ldy #0
suffix:
    lda request_suffix,y
    sta $ffe4
    iny
    cpy #request_suffix_end-request_suffix
    bne suffix
    jsr budget_init
send:
    jsr check_abort
    JCS done
    CMD $34
    JEQ reading
    cmp #20
    JNE error
    jsr tick
    JCS timeout
    jmp send
reading:
    SAY sent
    lda #0
    sta chunks
    jsr budget_init
receive:
    jsr check_abort
    JCS done
    CMD $35
    JEQ data
    cmp #21
    JEQ eof
    cmp #20
    JNE error
    jsr tick
    JCS timeout
    jmp receive
data:
    jsr printresponse
    inc chunks
    lda chunks
    cmp #64
    JEQ capped
    jsr budget_init
    jmp receive
eof:
    SAY finished
    jmp done
capped:
    SAY capmsg
    jmp done
timeout:
    SAY timemsg
    jmp done
bad_clock:
    SAY badclockmsg
    jmp done
error:
    pha
    SAY statusmsg
    pla
    jsr hex
    jsr newline
done:
    CMD $36
    jsr wipe
    jsr wipe_req
    jsr newline
    lda #0
    rts
budget_init:
    lda #0
    sta budget
    lda #$ff
    sta budget+1
    rts
tick:
    lda budget
    bne low
    dec budget+1
low:
    dec budget
    lda budget
    ora budget+1
    beq expired
    clc
    rts
expired:
    sec
    rts
check_abort:
    lda $ffe0
    and #$40
    beq not_abort
    lda $ffe2
    cmp #27
    beq aborted
    cmp #3
    beq aborted
not_abort:
    clc
    rts
aborted:
    sec
    rts
request_prefix: .ascii "GET / HTTP/1.1\r\nHost: "
request_prefix_end:
request_suffix: .ascii "\r\nConnection: close\r\n\r\n"
request_suffix_end:
budget: .word 0
chunks: .byte 0
; Input: max in limit, masked flag. Carry means cancelled.
; Input is ASCII, no command injection or control characters.
line:
    lda #0
    sta length
read:
    GIZMO_CALL GIZMO_GETCHAR
    cmp #3
    beq abort
    cmp #27
    beq abort
    cmp #13
    beq endline
    cmp #8
    beq erase
    cmp #127
    beq erase
    cmp #32
    bcc read
    cmp #127
    bcs read
    ldy length
    cpy limit
    bcs read
    sta buffer,y
    inc length
    ldx masked
    beq echo
    lda #'*'
echo:
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    bra read
erase:
    lda length
    beq read
    dec length
    ldy length
    lda #0
    sta buffer,y
    OUT 8
    OUT 32
    OUT 8
    bra read
endline:
    jsr newline
    clc
    rts
abort:
    sec
    rts
stash:
    lda length
    sta len1
    ldy #0
stashloop:
    cpy len1
    beq stashdone
    lda buffer,y
    sta first,y
    iny
    bra stashloop
stashdone:
    rts
pack_two:
    jsr req
    lda len1
    sta $ffe4
    lda length
    sta $ffe4
    ldy #0
pack1:
    cpy len1
    beq packsecond
    lda first,y
    sta $ffe4
    iny
    bra pack1
packsecond:
    ldy #0
pack2:
    cpy length
    beq packed
    lda buffer,y
    sta $ffe4
    iny
    bra pack2
packed:
    rts
req:
    lda #1
    sta $ffe5
    lda #0
    sta $ffe6
    lda #$f0
    sta $ffe7
    rts
wipe_req:
    jsr req
    ldy #0
    lda #0
wrloop:
    sta $ffe4
    iny
    bne wrloop
    rts
wipe:
    lda #0
    sta masked
    lda #0
    sta len1
    lda #0
    sta length
    ldy #0
    lda #0
wloop:
    sta first,y
    iny
    cpy #64
    bne wloop
    ldy #0
wloop2:
    sta buffer,y
    iny
    cpy #128
    bne wloop2
    rts
command:
    sta $ffe3
busy:
    lda $ffe3
    bmi busy
    rts
printresponse:
    lda #1
    sta $ffe5
    lda #0
    sta $ffe6
    lda #$f1
    sta $ffe7
    lda $ffe4
    sta left
    beq responseend
resp:
    lda $ffe4
    ; Render untrusted network bytes as text, not terminal escape sequences.
    cmp #13
    beq render
    cmp #10
    beq render
    cmp #32
    bcc replacement
    cmp #127
    bcc render
replacement:
    lda #'.'
render:
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    dec left
    bne resp
responseend:
    rts
puts:
    sta $20
    stx $21
    ldy #0
putloop:
    lda ($20),y
    beq putdone
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bne putloop
putdone:
    rts
newline:
    OUT 13
    OUT 10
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

intro: .asciz "HTTPSGET: TLS 1.2, verified certificate, port 443. Esc cancels.\r\nJoin Wi-Fi with NETCTL first. Set accurate UTC epoch from trusted clock.\r\n"
clockmsg: .asciz "UTC epoch (10 digits): "
badclockmsg: .asciz "Clock requires 10 digits.\r\n"
hostmsg: .asciz "Hostname: "
connecting: .asciz "Connecting...\r\n"
sent: .asciz "TLS verified; request queued; response:\r\n"
finished: .asciz "\r\n[Remote closed]\r\n"
capmsg: .asciz "\r\n[Response display limit reached]\r\n"
timemsg: .asciz "\r\n[Poll budget exhausted]\r\n"
statusmsg: .asciz "\r\nNetwork status (hex): "
length: .byte 0
len1: .byte 0
limit: .byte 0
masked: .byte 0
left: .byte 0
first: .space 64,0
buffer: .space 128,0
