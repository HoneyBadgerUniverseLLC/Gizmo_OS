; Native line-oriented shell, using only GizmoOS BRK console services.
; Workspace: $0800-$0842, pointer $10-$11 (kernel-owned).
.section .text.shell,"ax",@progbits
.global shell_start

.set line, $0800
.set line_len, $0840
.set overflow, $0841
.set last_cr, $0842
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
help_text: .asciz "help  version  about  sysinfo  echo [text]  clear\r\n"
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
