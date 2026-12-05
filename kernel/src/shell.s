; Native line-oriented shell, using only GizmoOS BRK console services.
; Workspace: $0C00-$0C49, pointer $10-$11 (kernel-owned).
.section .text.shell,"ax",@progbits
.global shell_start

.set line, $0c00
.set line_len, $0c40
.set overflow, $0c41
.set last_cr, $0c42
.set ptr, $10

.macro PRINT msg
    ldx #<\msg
    ldy #>\msg
    jsr print_string
.endm
.macro MATCH cmd
    ldx #<\cmd
    ldy #>\cmd
    jsr match_string
.endm

shell_start:
    lda #0
    sta last_cr
prompt:
    lda #0
    sta line_len
    sta overflow
    sta line
    PRINT prompt_text
read_line:
    lda #$03
    brk
    .byte $00
    cmp #$0a
    bne not_lf
    lda last_cr
    beq lf_submit
    lda #0
    sta last_cr
    bra read_line
lf_submit:
    jmp submit
not_lf:
    pha
    lda #0
    sta last_cr
    pla
    cmp #$0d
    bne not_cr
    lda #1
    sta last_cr
    jmp submit
not_cr:
    cmp #$03            ; Ctrl-C cancels the line
    beq cancel
    ldx overflow
    bne read_line       ; discard overlong line, never dispatch prefix
    cmp #$08
    beq erase
    cmp #$7f
    beq erase
    cmp #$20
    bcc read_line
    cmp #$7f
    bcs read_line
    ldx line_len
    cpx #63
    bcs too_long
    sta line,x
    inx
    stx line_len
    jsr shell_putc
    bra read_line
too_long:
    lda #1
    sta overflow
    lda #7
    jsr shell_putc
    bra read_line
erase:
    ldx line_len
    beq read_line
    dex
    stx line_len
    PRINT erase_text
    bra read_line
cancel:
    PRINT cancel_text
    jmp prompt
submit:
    PRINT newline_text
    lda overflow
    beq dispatch
    PRINT overflow_text
    jmp prompt
dispatch:
    ldx line_len
    lda #0
    sta line,x
    cpx #0
    bne nonempty
    jmp prompt
nonempty:
    MATCH cmd_help
    bcc not_help
    PRINT help_text
    jmp prompt
not_help:
    MATCH cmd_version
    bcc not_version
    PRINT version_text
    jmp prompt
not_version:
    MATCH cmd_about
    bcc not_about
    PRINT about_text
    jmp prompt
not_about:
    MATCH cmd_sysinfo
    bcc not_sysinfo
    PRINT sysinfo_text
    jmp prompt
not_sysinfo:
    MATCH cmd_clear
    bcc not_clear
    PRINT clear_text
    jmp prompt
not_clear:
    MATCH cmd_ascii
    bcc not_ascii
    jmp ascii_command
not_ascii:
    MATCH cmd_nim
    bcc not_nim
    jmp nim_command
not_nim:
    MATCH cmd_calc
    bcc not_calc
    jmp calc_usage
not_calc:
    ldy #0
    ldx #<calc_prefix
    lda #>calc_prefix
    stx ptr
    sta ptr+1
calc_match:
    lda (ptr),y
    bne calc_check
    jmp calc_command
calc_check:
    lda line,y
    jsr lower_ascii
    cmp (ptr),y
    bne check_echo
    iny
    bra calc_match
check_echo:
    MATCH cmd_echo
    bcc not_echo
    jmp prompt
not_echo:
    ; Echo accepts a literal space then printable text. Command names are
    ; ASCII case insensitive, payload case is retained.
    ldy #0
    ldx #<echo_prefix
    lda #>echo_prefix
    stx ptr
    sta ptr+1
echo_match:
    lda (ptr),y
    beq echo_output
    lda line,y
    jsr lower_ascii
    cmp (ptr),y
    bne unknown
    iny
    bra echo_match
echo_output:
    lda line,y
    beq echo_done
    jsr shell_putc
    iny
    bra echo_output
echo_done:
    PRINT newline_text
    jmp prompt
unknown:
    PRINT unknown_text
    jmp prompt

; Compare line with zero-terminated string at Y:X; carry set on exact match.
match_string:
    stx ptr
    sty ptr+1
    ldy #0
match_next:
    lda line,y
    jsr lower_ascii
    cmp (ptr),y
    bne match_fail
    cmp #0
    beq match_ok
    iny
    bra match_next
match_ok:
    sec
    rts
match_fail:
    clc
    rts
lower_ascii:
    cmp #$41
    bcc lower_done
    cmp #$5b
    bcs lower_done
    ora #$20
lower_done:
    rts

; Print zero-terminated string at Y:X; syscall preserves Y.
print_string:
    stx ptr
    sty ptr+1
    ldy #0
print_next:
    lda (ptr),y
    beq print_done
    jsr shell_putc
    iny
    bra print_next
print_done:
    rts
shell_putc:
    tax
    lda #$02
    brk
    .byte $00
    rts

prompt_text: .asciz "gizmo> "
newline_text: .asciz "\r\n"
erase_text: .byte 8,32,8,0
cancel_text: .asciz "^C\r\n"
overflow_text: .asciz "Line too long (63 chars).\r\n"
unknown_text: .asciz "Unknown command. Try help.\r\n"
help_text: .asciz "help  version  about  sysinfo  echo [text]  clear\r\nascii  calc HH+HH  nim\r\n"
version_text: .asciz "GizmoOS 0.1.0-dev / ABI 1.0\r\n"
about_text: .asciz "GizmoOS - Honey Badger Universe LLC\r\n"
sysinfo_text: .asciz "RP6502 / W65C02S / native kernel / USB console\r\n"
clear_text: .byte 27,91,50,74,27,91,72,0
cmd_help: .asciz "help"
cmd_version: .asciz "version"
cmd_about: .asciz "about"
cmd_sysinfo: .asciz "sysinfo"
cmd_clear: .asciz "clear"
cmd_echo: .asciz "echo"
echo_prefix: .asciz "echo "

cmd_ascii: .asciz "ascii"
cmd_nim: .asciz "nim"
cmd_calc: .asciz "calc"
calc_prefix: .asciz "calc "

; Built-in utilities and game use only the native console ABI.
; Work area is private to the shell; no application loader dependency.
.set calc_left, $0c43
.set calc_right, $0c44
.set calc_high, $0c45
.set calc_op, $0c46
.set stones, $0c47
.set take, $0c48
.set ascii_char, $0c49

; A = byte, Y preserved, X clobbered.
print_hex:
    pha
    lsr a
    lsr a
    lsr a
    lsr a
    jsr print_nibble
    pla
    and #$0f
print_nibble:
    tax
    lda hex_digits,x
    jmp shell_putc

; A = input char. Carry set on valid hexadecimal nibble.
parse_nibble:
    jsr lower_ascii
    cmp #$30
    bcc invalid_nibble
    cmp #$3a
    bcs letter_nibble
    sec
    sbc #$30
    sec
    rts
letter_nibble:
    cmp #$61
    bcc invalid_nibble
    cmp #$67
    bcs invalid_nibble
    sec
    sbc #$57
    sec
    rts
invalid_nibble:
    clc
    rts
parse_byte:
    lda line,y
    jsr parse_nibble
    bcc invalid_nibble
    asl a
    asl a
    asl a
    asl a
    sta calc_high
    iny
    lda line,y
    jsr parse_nibble
    bcc invalid_nibble
    ora calc_high
    iny
    sec
    rts

calc_command:
    lda line_len
    cmp #10
    bne calc_usage
    ldy #5
    jsr parse_byte
    bcc calc_usage
    sta calc_left
    lda line,y
    sta calc_op
    iny
    jsr parse_byte
    bcc calc_usage
    sta calc_right
    lda calc_op
    cmp #$2b
    beq calc_add
    cmp #$2d
    bne calc_usage
    lda calc_left
    sec
    sbc calc_right
    bra calc_result
calc_add:
    lda calc_left
    clc
    adc calc_right
calc_result:
    jsr print_hex
    PRINT newline_text
    jmp prompt
calc_usage:
    PRINT calc_usage_text
    jmp prompt

ascii_command:
    lda #$20
    sta ascii_char
ascii_row:
    lda ascii_char
    jsr print_hex
    lda #$3a
    jsr shell_putc
    lda #$20
    jsr shell_putc
ascii_next:
    lda ascii_char
    jsr shell_putc
    inc ascii_char
    lda ascii_char
    cmp #$7f
    beq ascii_done
    and #$0f
    bne ascii_next
    PRINT newline_text
    bra ascii_row
ascii_done:
    PRINT newline_text
    jmp prompt

; Print decimal 0..15.
print_small:
    cmp #10
    bcc small_digit
    pha
    lda #$31
    jsr shell_putc
    pla
    sec
    sbc #10
small_digit:
    clc
    adc #$30
    jmp shell_putc

nim_command:
    PRINT nim_intro
    lda #15
    sta stones
nim_turn:
    PRINT nim_remaining
    lda stones
    jsr print_small
    PRINT nim_question
nim_read:
    lda #$03
    brk
    .byte $00
    cmp #$0a
    beq nim_read
    cmp #$0d
    beq nim_read
    cmp #$03
    beq nim_quit
    jsr lower_ascii
    cmp #$71
    beq nim_quit
    cmp #$31
    bcc nim_bad
    cmp #$34
    bcs nim_bad
    sec
    sbc #$30
    cmp stones
    bcc nim_player
    beq nim_player
nim_bad:
    PRINT nim_invalid
    bra nim_read
nim_player:
    sta take
    jsr print_small
    PRINT newline_text
    lda stones
    sec
    sbc take
    sta stones
    beq nim_win
    ; Take the remainder modulo four, or one if already a multiple.
    and #3
    bne nim_computer
    lda #1
nim_computer:
    sta take
    PRINT nim_cpu
    lda take
    jsr print_small
    PRINT newline_text
    lda stones
    sec
    sbc take
    sta stones
    beq nim_lose
    jmp nim_turn
nim_win:
    PRINT nim_win_text
    jmp prompt
nim_lose:
    PRINT nim_lose_text
    jmp prompt
nim_quit:
    PRINT nim_quit_text
    jmp prompt
hex_digits: .ascii "0123456789ABCDEF"
calc_usage_text: .asciz "Usage: calc HH+HH or HH-HH (8-bit hex, wraps).\r\n"
nim_intro: .asciz "Nim: take 1-3 stones. Last stone wins. Q quits.\r\n"
nim_remaining: .asciz "Stones: "
nim_question: .asciz ". Take 1-3 or Q: "
nim_invalid: .asciz "\r\nInvalid move. Try again: "
nim_cpu: .asciz "Computer takes "
nim_win_text: .asciz "You win!\r\n"
nim_lose_text: .asciz "Computer wins.\r\n"
nim_quit_text: .asciz "\r\nGame ended.\r\n"
