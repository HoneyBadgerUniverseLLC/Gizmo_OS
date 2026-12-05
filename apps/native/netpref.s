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
menu:
    SAY prompt
    GIZMO_CALL GIZMO_GETCHAR
    cmp #3
    JEQ exit
    cmp #27
    JEQ exit
    cmp #'i'
    JEQ info
    cmp #'j'
    JEQ normal_join
    cmp #'v'
    JEQ save_join
    cmp #'f'
    JEQ forget
    cmp #'u'
    JEQ use_saved
    cmp #'l'
    JEQ leave
    cmp #'c'
    JEQ connect
    cmp #'s'
    JEQ send
    cmp #'r'
    JEQ receive
    cmp #'x'
    JEQ close
    jmp menu
info:
    CMD $30
    JNE report
    jsr printresponse
    jmp menu
normal_join:
    lda #$31
    sta join_cmd
    jmp join
save_join:
    SAY save_warning
    GIZMO_CALL GIZMO_GETCHAR
    cmp #'y'
    JNE cancelled
    lda #$3a
    sta join_cmd
join:
    jsr wipe
    SAY ssidmsg
    lda #32
    sta limit
    jsr line
    JCS cancelled
    jsr stash
    SAY passmsg
    lda #63
    sta limit
    lda #1
    sta masked
    jsr line
    JCS cancelled
    jsr pack_two
    lda join_cmd
    jsr command
    pha
    jsr wipe
    jsr wipe_req
    pla
    JNE report
    SAY joining
    jmp menu
forget:
    SAY forget_warning
    GIZMO_CALL GIZMO_GETCHAR
    cmp #'y'
    JNE cancelled
    CMD $3b
    jmp report
use_saved:
    CMD $3c
    jmp report
leave:
    CMD $32
    jmp report
connect:
    jsr wipe
    SAY hostmsg
    lda #63
    sta limit
    jsr line
    JCS cancelled
    jsr stash
    SAY portmsg
    lda #5
    sta limit
    jsr line
    JCS cancelled
    jsr pack_two
    CMD $33
    JNE report
    SAY connecting
    jmp menu
send:
    jsr wipe
    SAY sendmsg
    lda #126
    sta limit
    jsr line
    JCS cancelled
    jsr req
    lda length
    clc
    adc #2
    sta $ffe4
    ldy #0
sendloop:
    cpy length
    beq sendend
    lda buffer,y
    sta $ffe4
    iny
    bra sendloop
sendend:
    lda #13
    sta $ffe4
    lda #10
    sta $ffe4
    CMD $34
    jmp report
receive:
    CMD $35
    JNE report
    jsr printresponse
    jmp menu
close:
    CMD $36
    jmp report
cancelled:
    jsr wipe
    jsr wipe_req
    SAY cancelmsg
    jmp menu
report:
    pha
    SAY statusmsg
    pla
    jsr hex
    jsr newline
    jmp menu
exit:
    CMD $36
    jsr wipe
    jsr wipe_req
    jsr newline
    lda #0
    rts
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
    jsr newline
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
intro: .asciz "GizmoOS Wi-Fi profiles and raw TCP (NOT SSH/TLS)\r\nUse only trusted endpoints; never send secrets in plaintext.\r\n"
prompt: .asciz "\r\ni info j join v save f forget u saved l leave\r\nc connect s send r read x close Esc exit: "
ssidmsg: .asciz "\r\nSSID: "
passmsg: .asciz "Wi-Fi password (masked): "
hostmsg: .asciz "\r\nHost/IP: "
portmsg: .asciz "Port: "
sendmsg: .asciz "\r\nLine (CRLF appended): "
statusmsg: .asciz "\r\nStatus (hex): "
joining: .asciz "Join requested; use i to check IP.\r\n"
connecting: .asciz "Connect requested; use i to check TCP.\r\n"
cancelmsg: .asciz "\r\nCancelled.\r\n"
save_warning: .asciz "\r\nSave Wi-Fi password UNENCRYPTED in RIA flash and auto-join at boot? y confirms: "
forget_warning: .asciz "\r\nDisconnect and forget saved Wi-Fi profile? y confirms: "
join_cmd: .byte 0
length: .byte 0
len1: .byte 0
limit: .byte 0
masked: .byte 0
left: .byte 0
first: .space 64,0
buffer: .space 128,0
