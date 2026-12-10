; Native line-oriented shell, using only GizmoOS BRK console services.
; Workspace: $1E00-$1E49 (line, counters, built-in state). Zero page $10-$1C is kernel-owned:
;   $10-$11 string pointer, $12 payload counter, $13 result,
;   $14-$15 listing index, $16-$19 file offset, $1a-$1b bytes consumed,
;   $1c bytes produced.
.section .text.shell,"ax",@progbits
.global shell_start

.set line, $1e00
.set line_len, $1e40
.set overflow, $1e41
.set last_cr, $1e42
.set pkg_index, $1e4a
.set run_service, $1e4b
.set util_mode, $1e4c
.set util_lines, $1e4d
.set util_words, $1e51
.set util_bytes, $1e55
.set util_inword, $1e59
.set util_value, $1e5a
.set util_trial, $1e5e
.set util_digit, $1e62
.set util_power, $1e63
.set util_started, $1e64
.set util_byte, $1e65
.set ptr, $10
.set remaining, $12
.set stor_status, $13
.set ls_index, $14
.set cat_off, $16
.set cat_got, $1a
.set cat_count, $1c
.set wtmp, $1d
.set wtmp2, $1e
.set app_base, $2000
.set app_max, $df00

; Storage service v1 through the RIA register window. $FFE3 takes the
; command and reports bit 7 busy / bits 6..0 result. The request block lives
; at XRAM $F000 and the response block at XRAM $F100; RW0 reaches XRAM.
.set stor_ctl, $ffe3
.set rw0_data, $ffe4
.set rw0_step, $ffe5
.set rw0_addr, $ffe6
.set req_blk, $f000
.set resp_blk, $f100

.set stor_ok, 0
.set stor_no_media, 1
.set stor_no_volume, 2
.set stor_not_found, 3
.set stor_io, 4
.set stor_range, 5
.set stor_bad_request, 6
.set stor_unsupported, 7
.set stor_end, 8
.set stor_budget, 9
.set stor_is_dir, 10
.set stor_exists, 11
.set stor_full, 12

.set svc_info, 1
.set svc_mount, 2
.set svc_ls, 3
.set svc_cat, 4
.set svc_stat, 5
.set svc_write, 6
.set svc_delete, 7
.set svc_rename, 8
.set svc_read, 9
.set svc_cd, 10
.set svc_pwd, 11
.set svc_path_stat, 12
.set svc_path_cat, 13
.set svc_path_read, 14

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
    lda #$61             ; optional management prompt-ready notification
    jsr stor_cmd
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

    MATCH cmd_utilhelp
    bcc 1f
    PRINT util_help
    jmp prompt
1:  MATCH cmd_uname
    bcs util_uname
    MATCH cmd_unamea
    bcc 2f
util_uname:
    PRINT sysinfo_text
    jmp prompt
2:  MATCH cmd_mem
    bcc 3f
    PRINT mem_text
    jmp prompt
3:  MATCH cmd_dir
    bcc 4f
    jmp ls_command
4:  MATCH cmd_cls
    bcc 5f
    PRINT clear_text
    jmp prompt
5:  MATCH cmd_head
    bcs util_usage
    MATCH cmd_wc
    bcs util_usage
    MATCH cmd_od
    bcs util_usage
    MATCH cmd_hexdump
    bcc 6f
util_usage:
    PRINT util_file_usage
    jmp prompt
6:  ldx #<head_prefix
    ldy #>head_prefix
    jsr match_prefix
    bcc 7f
    lda #0
    jmp util_file
7:  ldx #<wc_prefix
    ldy #>wc_prefix
    jsr match_prefix
    bcc 8f
    lda #1
    jmp util_file
8:  ldx #<od_prefix
    ldy #>od_prefix
    jsr match_prefix
    bcs util_hex
    ldx #<hexdump_prefix
    ldy #>hexdump_prefix
    jsr match_prefix
    bcc 9f
util_hex:
    lda #2
    jmp util_file
9:  ldx #<type_prefix
    ldy #>type_prefix
    jsr match_prefix
    bcc 10f
    jmp cat_command
10: ldx #<rm_prefix
    ldy #>rm_prefix
    jsr match_prefix
    bcc 11f
    jmp del_command
11: ldx #<mv_prefix
    ldy #>mv_prefix
    jsr match_prefix
    bcc 12f
    jmp ren_command
12:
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
    MATCH cmd_coproc
    bcc not_coproc
    jmp coproc_command
not_coproc:
    MATCH cmd_cpget
    bcc not_cpget
    jmp cpget_command
not_cpget:
    MATCH cmd_clear
    bcc not_clear
    PRINT clear_text
    jmp prompt
not_clear:
    MATCH cmd_ls
    bcc not_ls
    jmp ls_command
not_ls:
    MATCH cmd_mount
    bcc not_mount_cmd
    jmp mount_command
not_mount_cmd:
    MATCH cmd_df
    bcc not_df
    jmp df_command
not_df:
    MATCH cmd_pwd
    bcc not_pwd
    jmp pwd_command
not_pwd:
    MATCH cmd_cd
    bcc not_cd_bare
    PRINT cd_usage_text
    jmp prompt
not_cd_bare:
    ldx #<cd_prefix
    ldy #>cd_prefix
    jsr match_prefix
    bcc not_cd
    jmp cd_command
not_cd:
    MATCH cmd_cat
    bcc not_cat_bare
    PRINT cat_usage_text
    jmp prompt
not_cat_bare:
    ldx #<cat_prefix
    ldy #>cat_prefix
    jsr match_prefix
    bcc not_cat
    jmp cat_command
not_cat:
    MATCH cmd_stat
    bcc not_stat_bare
    PRINT stat_usage_text
    jmp prompt
not_stat_bare:
    ldx #<stat_prefix
    ldy #>stat_prefix
    jsr match_prefix
    bcc not_stat
    jmp stat_command
not_stat:
    MATCH cmd_runram
    bcc not_runram
    jmp runram_command
not_runram:
    MATCH cmd_run
    bcc not_run_bare
    PRINT run_usage_text
    jmp prompt
not_run_bare:
    ldx #<run_prefix
    ldy #>run_prefix
    jsr match_prefix
    bcc not_run
    jmp run_command
not_run:
    MATCH cmd_apps
    bcc not_apps
    jmp apps_command
not_apps:
    MATCH cmd_pkg
    bcc not_pkg
    jmp pkg_command
not_pkg:
    MATCH cmd_write
    bcc not_write_bare
    PRINT write_usage_text
    jmp prompt
not_write_bare:
    ldx #<write_prefix
    ldy #>write_prefix
    jsr match_prefix
    bcc not_write
    jmp write_command
not_write:
    MATCH cmd_del
    bcc not_del_bare
    PRINT del_usage_text
    jmp prompt
not_del_bare:
    ldx #<del_prefix
    ldy #>del_prefix
    jsr match_prefix
    bcc not_del
    jmp del_command
not_del:
    MATCH cmd_ren
    bcc not_ren_bare
    PRINT ren_usage_text
    jmp prompt
not_ren_bare:
    ldx #<ren_prefix
    ldy #>ren_prefix
    jsr match_prefix
    bcc not_ren
    jmp ren_command
not_ren:
    ldx #<ls_prefix
    ldy #>ls_prefix
    jsr match_prefix
    bcc not_ls_usage
    jmp ls_usage
not_ls_usage:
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
help_text: .asciz "help  version  about  sysinfo  echo [text]  clear\r\nascii  calc HH+HH  nim\r\nls  cd PATH  cat PATH  stat PATH  mount  df  pwd\r\nrun NAME  apps  pkg list\r\nwrite NAME text  del NAME  ren OLD NEW\r\ncoproc  cpget\r\nhelp utils  (Unix-style utilities)\r\n"
version_text: .asciz "GizmoOS 0.1.0-dev / ABI 1.0\r\n"
about_text: .asciz "GizmoOS - Honey Badger Universe LLC\r\n"
sysinfo_text: .asciz "RP6502 / W65C02S / native kernel / USB console\r\n"
clear_text: .byte 27,91,50,74,27,91,72,0
cmd_help: .asciz "help"
cmd_version: .asciz "version"
cmd_about: .asciz "about"
cmd_sysinfo: .asciz "sysinfo"
cmd_clear: .asciz "clear"
cmd_coproc: .asciz "coproc"
cmd_cpget: .asciz "cpget"
cmd_echo: .asciz "echo"
echo_prefix: .asciz "echo "

cmd_ascii: .asciz "ascii"
cmd_nim: .asciz "nim"
cmd_calc: .asciz "calc"
calc_prefix: .asciz "calc "

; Built-in utilities and game use only the native console ABI.
; Work area is private to the shell; no application loader dependency.
.set calc_left, $1e43
.set calc_right, $1e44
.set calc_high, $1e45
.set calc_op, $1e46
.set stones, $1e47
.set take, $1e48
.set ascii_char, $1e49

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

; Forward-only VGA compute demonstration: 12345 * 12345.
; The worker result appears on the display, not in the CPU mailbox.
coproc_command:
    jsr req_begin
    ldx #0
cp_demo_loop:
    lda cp_demo_req,x
    sta rw0_data
    inx
    cpx #10
    bcc cp_demo_loop
    lda #$20
    jsr stor_cmd
    bne cp_demo_error
    PRINT cp_sent
    jmp prompt
cp_demo_error:
    cmp #15
    bne cp_demo_report
    PRINT cp_occupied
    jmp prompt
cp_demo_report:
    jsr stor_report
    jmp prompt
cp_demo_req: .byte 2,8,$39,$30,0,0,$39,$30,0,0
cp_sent: .asciz "Sent VGA compute request; use cpget on return-enabled firmware.\r\n"
cp_occupied: .asciz "Previous job not collected; use cpget.\r\n"
cp_wait: .asciz "Job pending.\r\n"
cp_timeout: .asciz "Coprocessor response timed out.\r\n"
cp_empty: .asciz "No coprocessor job.\r\n"
cp_bad: .asciz "Invalid coprocessor response.\r\n"
cp_result_text: .asciz "Result (id, op, status, data in hex): "
cpget_command:
    lda #$21
    jsr stor_cmd
    beq cpget_ok
    cmp #13
    beq cpget_wait
    cmp #14
    beq cpget_timeout
    cmp #16
    beq cpget_empty
    jsr stor_report
    jmp prompt
cpget_wait:
    PRINT cp_wait
    jmp prompt
cpget_timeout:
    PRINT cp_timeout
    jmp prompt
cpget_empty:
    PRINT cp_empty
    jmp prompt
cpget_ok:
    jsr resp_begin
    lda rw0_data
    cmp #4
    bcc cpget_bad
    cmp #37
    bcs cpget_bad
    sta remaining
    PRINT cp_result_text
cpget_loop:
    lda rw0_data
    jsr print_hex
    dec remaining
    bne cpget_loop
    PRINT newline_text
    jmp prompt
cpget_bad:
    PRINT cp_bad
    jmp prompt

; ---- Read-only storage commands (storage ABI v1) -----------------------
; All access goes through the RIA service; the kernel never reads USB or
; media directly and never writes to XRAM outside the documented blocks.

; Set RW0 to the request block.
req_begin:
    lda #1
    sta rw0_step
    lda #<req_blk
    sta rw0_addr
    lda #>req_blk
    sta rw0_addr+1
    rts

; Set RW0 to the response block.
resp_begin:
    lda #1
    sta rw0_step
    lda #<resp_blk
    sta rw0_addr
    lda #>resp_blk
    sta rw0_addr+1
    rts

; Copy the 8.3 name at line,y into the request block, NUL terminated.
; Carry set on success; Y advances past the name. Max 12 characters.
stor_name:
    jsr req_begin
    ldx #0
sn_loop:
    lda line,y
    beq sn_end
    cmp #$20            ; a space ends the name; 8.3 never contains one
    beq sn_end
    cpx #12
    bcs sn_bad
    cmp #$20
    bcc sn_bad
    sta rw0_data
    inx
    iny
    bra sn_loop
sn_end:
    cpx #0
    beq sn_bad
    lda #0
    sta rw0_data
    sec
    rts
sn_bad:
    clc
    rts

; Copy one path token to the extended request area. Reject trailing arguments.
stor_path:
    lda #32
    jsr req_at
    ldx #0
path_loop:
    lda line,y
    beq path_end
    cmp #32
    beq path_spaces
    cpx #63
    bcs sn_bad
    sta rw0_data
    inx
    iny
    bra path_loop
path_spaces:
    iny
    lda line,y
    cmp #32
    beq path_spaces
    bne sn_bad
path_end:
    cpx #0
    beq sn_bad
    lda #0
    sta rw0_data
    sec
    rts

; A = command. Queue it and wait for the result; returns A = status.
stor_cmd:
    sta stor_ctl
sc_wait:
    lda stor_ctl
    bmi sc_wait
    and #$7f
    sta stor_status
    rts

; Print the response payload. An empty payload with an error is reported as
; "<line>: <message>" so a missing storage build still says why.
stor_payload:
    jsr resp_begin
    lda rw0_data
    sta remaining
    bne sp_loop
    lda stor_status
    beq sp_done
    jmp stor_report
sp_loop:
    lda rw0_data
    jsr shell_putc
    dec remaining
    bne sp_loop
sp_done:
    rts

; A = status. Print "<line>: <message>\r\n".
stor_report:
    sta stor_status
    ldx #<line
    ldy #>line
    jsr print_string
    PRINT colon_text
    lda stor_status
    cmp #stor_no_media
    beq sr_no_media
    cmp #stor_no_volume
    beq sr_no_volume
    cmp #stor_not_found
    beq sr_not_found
    cmp #stor_io
    beq sr_io
    cmp #stor_range
    beq sr_range
    cmp #stor_bad_request
    beq sr_bad_request
    cmp #stor_unsupported
    beq sr_unsupported
    cmp #stor_budget
    beq sr_budget
    cmp #stor_is_dir
    beq sr_is_dir
    cmp #stor_exists
    beq sr_exists
    cmp #stor_full
    beq sr_full
    PRINT msg_unknown_status
    rts
sr_no_media:
    PRINT msg_no_media
    rts
sr_no_volume:
    PRINT msg_no_volume
    rts
sr_not_found:
    PRINT msg_not_found
    rts
sr_io:
    PRINT msg_io
    rts
sr_range:
    PRINT msg_range
    rts
sr_bad_request:
    PRINT msg_bad_request
    rts
sr_unsupported:
    PRINT msg_unsupported
    rts
sr_budget:
    PRINT msg_budget
    rts
sr_is_dir:
    PRINT msg_is_dir
    rts
sr_exists:
    PRINT msg_exists
    rts
sr_full:
    PRINT msg_full
    rts

bad_name:
    ldx #<line
    ldy #>line
    jsr print_string
    PRINT bad_name_text
    jmp prompt

ls_usage:
    PRINT ls_usage_text
    jmp prompt

; List root entries one per service call until END.
ls_command:
    lda #0
    sta ls_index
    sta ls_index+1
ls_next:
    lda #1
    sta rw0_step
    lda #<(req_blk+13)
    sta rw0_addr
    lda #>(req_blk+13)
    sta rw0_addr+1
    lda ls_index
    sta rw0_data
    lda ls_index+1
    sta rw0_data
    lda #svc_ls
    jsr stor_cmd
    cmp #stor_end
    beq ls_done
    cmp #stor_ok
    bne ls_error
    jsr stor_payload
    inc ls_index
    bne ls_count
    inc ls_index+1
ls_count:
    lda ls_index+1
    cmp #2
    bcs ls_limit
    bra ls_next
ls_done:
    jmp prompt
ls_error:
    jsr stor_report
    jmp prompt
ls_limit:
    PRINT ls_limit_text
    jmp prompt

; Show the mounted volume and sector count.
mount_command:
    lda #svc_mount
    bra info_run
df_command:
    lda #svc_info
info_run:
    jsr stor_cmd
    jsr stor_payload
    jmp prompt

cd_command:
    jsr stor_path
    bcc pwd_bad
    lda #svc_cd
    bra pwd_run
pwd_bad:
    jmp bad_name
pwd_command:
    lda #svc_pwd
pwd_run:
    jsr stor_cmd
    cmp #stor_ok
    bne pwd_error
    jsr stor_payload
    jmp prompt
pwd_error:
    jsr stor_report
    jmp prompt

; Copy the file named after "cat " in bounded chunks until the service
; reports end of data. Control bytes arrive already escaped.
cat_command:
    jsr stor_path
    bcs cat_name_ok
    jmp bad_name
cat_name_ok:
    lda #0
    sta cat_off
    sta cat_off+1
    sta cat_off+2
    sta cat_off+3
cat_next:
    lda #1
    sta rw0_step
    lda #<(req_blk+13)
    sta rw0_addr
    lda #>(req_blk+13)
    sta rw0_addr+1
    lda cat_off
    sta rw0_data
    lda cat_off+1
    sta rw0_data
    lda cat_off+2
    sta rw0_data
    lda cat_off+3
    sta rw0_data
    lda #svc_path_cat
    jsr stor_cmd
    cmp #stor_end
    beq cat_done
    cmp #stor_ok
    bne cat_error
    jsr resp_begin
    lda rw0_data        ; payload length
    lda rw0_data        ; bytes consumed, low
    sta cat_got
    lda rw0_data        ; bytes consumed, high
    sta cat_got+1
    lda rw0_data        ; bytes produced
    sta cat_count
    beq cat_advance
cat_put:
    lda rw0_data
    jsr shell_putc
    dec cat_count
    bne cat_put
cat_advance:
    clc
    lda cat_off
    adc cat_got
    sta cat_off
    lda cat_off+1
    adc cat_got+1
    sta cat_off+1
    lda cat_off+2
    adc #0
    sta cat_off+2
    lda cat_off+3
    adc #0
    sta cat_off+3
    lda cat_got
    ora cat_got+1
    beq cat_done
    bra cat_next
cat_done:
    jmp prompt
cat_error:
    jsr stor_report
    jmp prompt

stat_command:
    jsr stor_path
    bcs stat_name_ok
    jmp bad_name
stat_name_ok:
    lda #svc_path_stat
    jsr stor_cmd
    cmp #stor_ok
    bne stat_error
    jsr stor_payload
    jmp prompt
stat_error:
    jsr stor_report
    jmp prompt

; Compare the line with the zero-terminated prefix at Y:X. Carry set on a
; match, with Y left just past the prefix.
match_prefix:
    stx ptr
    sty ptr+1
    ldy #0
mp_next:
    lda (ptr),y
    beq mp_ok
    sta stor_status
    lda line,y
    jsr lower_ascii
    cmp stor_status
    bne mp_fail
    iny
    bra mp_next
mp_ok:
    sec
    rts
mp_fail:
    clc
    rts

cmd_ls: .asciz "ls"
cmd_cat: .asciz "cat"
cmd_stat: .asciz "stat"
cmd_run: .asciz "run"
cmd_runram: .asciz "runram"
cmd_apps: .asciz "apps"
cmd_pkg: .asciz "pkg list"
cmd_write: .asciz "write"
cmd_del: .asciz "del"
cmd_ren: .asciz "ren"
cmd_mount: .asciz "mount"
cmd_df: .asciz "df"
cmd_pwd: .asciz "pwd"
cmd_cd: .asciz "cd"
cd_prefix: .asciz "cd "
cd_usage_text: .asciz "cd: usage: cd <8.3 path>\r\n"
cat_prefix: .asciz "cat "
run_prefix: .asciz "run "
write_prefix: .asciz "write "
del_prefix: .asciz "del "
ren_prefix: .asciz "ren "
stat_prefix: .asciz "stat "
ls_prefix: .asciz "ls "
colon_text: .asciz ": "
pwd_text: .asciz "pwd: /\r\n"
bad_name_text: .asciz ": invalid 8.3 name\r\n"
ls_usage_text: .asciz "ls: no arguments; current directory.\r\n"
cat_usage_text: .asciz "cat: usage: cat <8.3 name>\r\n"
write_usage_text: .asciz "write: usage: write <8.3 name> <text>\r\n"
run_usage_text: .asciz "run: usage: run <8.3 name>\r\n"
run_empty_text: .asciz "run: file is empty\r\n"
run_big_text: .asciz "run: file too large for the app slot\r\n"
del_usage_text: .asciz "del: usage: del <8.3 name>\r\n"
ren_usage_text: .asciz "ren: usage: ren <old> <new>\r\n"
stat_usage_text: .asciz "stat: usage: stat <8.3 name>\r\n"
ls_limit_text: .asciz "ls: too many entries\r\n"
msg_no_media: .asciz "no USB media\r\n"
msg_no_volume: .asciz "no usable FAT volume\r\n"
msg_not_found: .asciz "not found\r\n"
msg_io: .asciz "read error\r\n"
msg_range: .asciz "offset out of range\r\n"
msg_bad_request: .asciz "invalid 8.3 name\r\n"
msg_unsupported: .asciz "not supported\r\n"
msg_budget: .asciz "directory too large to scan; try again\r\n"
msg_is_dir: .asciz "is a directory; use ls\r\n"
msg_exists: .asciz "already exists\r\n"
msg_full: .asciz "no space left\r\n"
msg_unknown_status: .asciz "storage error\r\n"

; ---- Write commands (storage ABI v1, write-enabled builds only) --------
; The service answers "not supported" when the firmware cannot write, so
; these cost nothing but a message on the read-only candidate.

; Set RW0 to req_blk+n, where n is A.
req_at:
    clc
    adc #<req_blk
    sta rw0_addr
    lda #>req_blk
    adc #0
    sta rw0_addr+1
    lda #1
    sta rw0_step
    rts

; write NAME text: create a file whose contents are the rest of the line.
write_command:
    jsr stor_name
    bcs write_named
    jmp bad_name
write_named:
ws_skip:                  ; the separator spaces are not file data
    cpy line_len
    beq ws_done
    lda line,y
    cmp #$20
    bne ws_done
    iny
    bra ws_skip
ws_done:
    tya
    sta wtmp              ; first data character
    lda line_len
    sec
    sbc wtmp
    sta wtmp2             ; length, 0 for an empty file
    lda #13
    jsr req_at
    lda wtmp2
    sta rw0_data
    lda #0
    sta rw0_data
    ldy wtmp
write_copy:
    cpy line_len
    beq write_send
    lda line,y
    sta rw0_data
    iny
    bra write_copy
write_send:
    lda #svc_write
    jsr stor_cmd
    cmp #stor_ok
    bne write_failed
    jsr stor_payload
    jmp prompt
write_failed:
    jsr stor_report
    jmp prompt

del_command:
    jsr stor_name
    bcs del_named
    jmp bad_name
del_named:
    lda line,y
    beq del_send
    cmp #32
    bne del_bad_args
    iny
    bra del_named
del_bad_args:
    jmp bad_name
del_send:
    lda #svc_delete
    jsr stor_cmd
    cmp #stor_ok
    bne del_failed
    jsr stor_payload
    jmp prompt
del_failed:
    jsr stor_report
    jmp prompt

; ren OLD NEW: the second name goes at req_blk+16.
ren_command:
    jsr stor_name
    bcs ren_first
    jmp bad_name
ren_first:
    sty wtmp
    lda #16
    jsr req_at
    ldy wtmp
    ldx #0
ren_skip:
    lda line,y
    cmp #32
    bne ren_copy
    iny
    bra ren_skip
ren_copy:
    cpy line_len
    beq ren_end
    lda line,y
    iny
    cmp #$20
    beq ren_trailing
    cpx #12
    bcs ren_bad
    sta rw0_data
    inx
    bra ren_copy
ren_trailing:
    lda line,y
    beq ren_end
    cmp #32
    bne ren_bad
    iny
    bra ren_trailing
ren_end:
    cpx #0
    beq ren_bad
    lda #0
    sta rw0_data
    lda #svc_rename
    jsr stor_cmd
    cmp #stor_ok
    bne ren_failed
    jsr stor_payload
    jmp prompt
ren_failed:
    jsr stor_report
    jmp prompt
ren_bad:
    jmp bad_name

; ---- run NAME: load an application at $2000 and call it -----------------
; The app is entered with JSR and must return with RTS, leaving the stack
; balanced. It may use the console ABI; the shell resets its own state after
; the call. Maximum image size is app_max bytes.

resp_at:
    clc
    adc #<resp_blk
    sta rw0_addr
    lda #>resp_blk
    adc #0
    sta rw0_addr+1
    lda #1
    sta rw0_step
    rts

apps_command:
    PRINT apps_menu
apps_read:
    lda #3
    brk
    .byte 0
    cmp #27
    beq apps_exit
    cmp #3
    beq apps_exit
    cmp #'1'
    bcc apps_read
    cmp #'9'
    bcs apps_read
    sec
    sbc #'1'
    asl
    tax
    jsr apps_copy_name
    ldy #4
    jmp run_command
apps_copy_name:
    lda apps_names,x
    sta ptr
    lda apps_names+1,x
    sta ptr+1
    ldy #0
apps_copy:
    lda (ptr),y
    sta line,y
    beq apps_launch
    iny
    bra apps_copy
apps_launch:
    sty line_len
    rts
apps_exit:
    PRINT newline_text
    jmp prompt
apps_menu: .asciz "Applications (USB root)\r\n1 Hello  2 Catalog  3 Hex  4 Nim\r\n5 Notes  6 Stack language  7 Editor  8 Save editor\r\nChoose 1-8 or Esc: "
apps_names: .word apps_hello, apps_catalog, apps_hex, apps_nim, apps_notes, apps_forth, apps_editor, apps_pedit
apps_hello: .asciz "run HELLO.BIN"
apps_catalog: .asciz "run CATALOG.BIN"
apps_hex: .asciz "run HEX.BIN"
apps_nim: .asciz "run NIM.BIN"
apps_notes: .asciz "run NOTES.BIN"
apps_forth: .asciz "run FORTH.BIN"
apps_editor: .asciz "run EDITOR.BIN"
apps_pedit: .asciz "run PEDIT.BIN"

; Inventory of the supported starter applications, using actual FAT stat.
pkg_command:
    PRINT pkg_header
    lda #0
    sta pkg_index
pkg_next:
    ldx pkg_index
    jsr apps_copy_name
    lda #'p'
    sta line
    lda #'k'
    sta line+1
    lda #'g'
    sta line+2
    ldy #4
    jsr stor_name
    bcc pkg_done
    lda #svc_stat
    jsr stor_cmd
    cmp #stor_ok
    beq pkg_present
    cmp #stor_not_found
    beq pkg_missing
    jsr stor_report
    bra pkg_done
pkg_missing:
    jsr stor_report
    bra pkg_advance
pkg_present:
    jsr stor_payload
pkg_advance:
    inc pkg_index
    inc pkg_index
    lda pkg_index
    cmp #16
    bcc pkg_next
pkg_done:
    jmp prompt
pkg_header: .asciz "Starter package inventory (USB root)\r\n"


runram_command:
    lda #$60
    sta run_service
    jmp run_named
run_command:
    lda #svc_path_read
    sta run_service
    jsr stor_path
    bcs run_named
    jmp bad_name
run_named:
    lda #0
    sta cat_off
    sta cat_off+1
    sta cat_off+2
    sta cat_off+3
    sta cat_got
    sta cat_got+1
    lda #<app_base
    sta ls_index
    lda #>app_base
    sta ls_index+1
run_chunk:
    lda #13
    jsr req_at
    lda cat_off
    sta rw0_data
    lda cat_off+1
    sta rw0_data
    lda cat_off+2
    sta rw0_data
    lda cat_off+3
    sta rw0_data
    lda run_service
    jsr stor_cmd
    cmp #stor_end
    beq run_start
    cmp #stor_ok
    beq run_have_chunk
    jmp run_failed
run_have_chunk:
    jsr resp_begin
    lda rw0_data            ; payload length (consumed + 2)
    sta cat_count
    lda rw0_data            ; consumed low
    sta wtmp
    lda rw0_data            ; consumed high
    sta wtmp2
    bne run_bad_chunk
    lda wtmp
    beq run_bad_chunk
    cmp #254
    bcs run_bad_chunk
    clc
    adc #2
    cmp cat_count
    bne run_bad_chunk
    clc
    lda cat_got
    adc wtmp
    sta cat_got
    lda cat_got+1
    adc wtmp2
    sta cat_got+1
    lda cat_got+1
    cmp #>app_max
    bcc run_size_ok
    bne run_too_big
    lda cat_got
    bne run_too_big
run_size_ok:
    lda #3
    jsr resp_at
run_copy:
    lda wtmp
    ora wtmp2
    beq run_advance
    lda rw0_data
    sta (ls_index)
    inc ls_index
    bne run_no_carry
    inc ls_index+1
run_no_carry:
    lda wtmp
    bne run_dec_low
    dec wtmp2
run_dec_low:
    dec wtmp
    bra run_copy
run_advance:
    ; offset for the next request is the distance already written
    lda ls_index
    sec
    sbc #<app_base
    sta cat_off
    lda ls_index+1
    sbc #>app_base
    sta cat_off+1
    jmp run_chunk
run_start:
    lda cat_got
    ora cat_got+1
    beq run_empty
    jsr app_base
    PRINT newline_text
    jmp prompt
run_empty:
    PRINT run_empty_text
    jmp prompt
run_too_big:
    PRINT run_big_text
    jmp prompt
run_bad_chunk:
    lda #stor_io
run_failed:
    jsr stor_report
    jmp prompt


; Unix-style utilities. A single streaming reader serves three commands;
; no file is loaded into the application's SRAM slot.
util_file:
    sta util_mode
    jsr stor_path
    bcs util_valid
    jmp bad_name
util_valid:
    ldx #12
    lda #0
1:  sta util_lines,x
    dex
    bpl 1b
    sta cat_off
    sta cat_off+1
    sta cat_off+2
    sta cat_off+3
util_next:
    lda #13
    jsr req_at
    ldx #0
2:  lda cat_off,x
    sta rw0_data
    inx
    cpx #4
    bne 2b
    lda #svc_path_read
    jsr stor_cmd
    cmp #stor_end
    bne 3f
    jmp util_done
3:  cmp #stor_ok
    beq 4f
    jmp util_error
4:  jsr resp_begin
    lda rw0_data
    sta cat_count
    lda rw0_data
    sta cat_got
    lda rw0_data
    bne util_bad_reply
    lda cat_got
    beq util_bad_reply
    cmp #254
    bcs util_bad_reply
    clc
    adc #2
    cmp cat_count
    bne util_bad_reply
    lda cat_got
    sta cat_count
util_read:
    lda rw0_data
    sta util_byte
    ldx util_mode
    beq util_head
    cpx #1
    beq util_wc
    jmp util_dump
util_bad_reply:
    lda #stor_io
util_error:
    jsr stor_report
    jmp prompt
util_head:
    lda util_byte
    jsr util_safe_char
    lda util_byte
    cmp #10
    bne util_advance
    inc util_lines
    lda util_lines
    cmp #10
    bne util_advance
    jmp prompt
util_wc:
    lda util_byte
    cmp #10
    bne 5f
    ldx #0
    jsr util_inc
5:  lda util_byte
    cmp #32
    beq util_space
    cmp #9
    bcc util_word
    cmp #14
    bcc util_space
util_word:
    lda util_inword
    bne util_advance
    lda #1
    sta util_inword
    ldx #4
    jsr util_inc
    bra util_advance
util_space:
    lda #0
    sta util_inword
    bra util_advance
util_dump:
    lda util_bytes
    and #15
    bne 6f
    lda util_bytes
    beq dump_address
    PRINT newline_text
dump_address:
    lda util_bytes+1
    jsr print_hex
    lda util_bytes
    jsr print_hex
    lda #':'
    jsr shell_putc
6:  lda #' '
    jsr shell_putc
    lda util_byte
    jsr print_hex
util_advance:
    ldx #8
    jsr util_inc
    lda util_mode
    cmp #2
    bne 7f
    lda util_bytes+1
    beq 7f
    PRINT dump_limit
    jmp prompt
7:  dec cat_count
    beq 8f
    jmp util_read
8:  clc
    lda cat_off
    adc cat_got
    sta cat_off
    lda cat_off+1
    adc #0
    sta cat_off+1
    lda cat_off+2
    adc #0
    sta cat_off+2
    lda cat_off+3
    adc #0
    sta cat_off+3
    jmp util_next
util_done:
    lda util_mode
    cmp #1
    beq util_wc_done
    cmp #2
    bne 10f
    lda util_bytes
    beq 10f
    PRINT newline_text
10: jmp prompt
util_wc_done:
    ldx #0
    jsr util_decimal
    lda #' '
    jsr shell_putc
    ldx #4
    jsr util_decimal
    lda #' '
    jsr shell_putc
    ldx #8
    jsr util_decimal
    PRINT newline_text
    jmp prompt

; A printable byte or CR/LF/TAB; everything else is escaped.
util_safe_char:
    cmp #9
    beq util_safe
    cmp #10
    beq util_safe
    cmp #13
    beq util_safe
    cmp #32
    bcc util_escape
    cmp #127
    bcc util_safe
util_escape:
    pha
    lda #92
    jsr shell_putc
    lda #'x'
    jsr shell_putc
    pla
    jmp print_hex
util_safe:
    jmp shell_putc

; Increment one of the three 32-bit counters at offsets 0, 4, 8.
util_inc:
    inc util_lines,x
    bne 11f
    inc util_lines+1,x
    bne 11f
    inc util_lines+2,x
    bne 11f
    inc util_lines+3,x
11: rts

; Unsigned 32-bit decimal using powers of ten; at most 90 subtractions.
util_decimal:
    ldy #0
12: lda util_lines,x
    sta util_value,y
    inx
    iny
    cpy #4
    bne 12b
    lda #0
    sta util_power
    sta util_started
decimal_next:
    lda #'0'
    sta util_digit
decimal_try:
    ldx util_power
    sec
    lda util_value
    sbc util_powers,x
    sta util_trial
    lda util_value+1
    sbc util_powers+1,x
    sta util_trial+1
    lda util_value+2
    sbc util_powers+2,x
    sta util_trial+2
    lda util_value+3
    sbc util_powers+3,x
    sta util_trial+3
    bcc decimal_emit
    ldx #3
13: lda util_trial,x
    sta util_value,x
    dex
    bpl 13b
    inc util_digit
    bra decimal_try
decimal_emit:
    lda util_digit
    cmp #'0'
    bne decimal_print
    lda util_started
    bne decimal_print
    lda util_power
    cmp #36
    bne decimal_advance
decimal_print:
    lda #1
    sta util_started
    lda util_digit
    jsr shell_putc
decimal_advance:
    clc
    lda util_power
    adc #4
    sta util_power
    cmp #40
    bne decimal_next
    rts
util_powers:
    .long 1000000000,100000000,10000000,1000000,100000,10000,1000,100,10,1
cmd_utilhelp: .asciz "help utils"
cmd_uname: .asciz "uname"
cmd_unamea: .asciz "uname -a"
cmd_mem: .asciz "mem"
cmd_dir: .asciz "dir"
cmd_cls: .asciz "cls"
cmd_head: .asciz "head"
cmd_wc: .asciz "wc"
cmd_od: .asciz "od"
cmd_hexdump: .asciz "hexdump"
head_prefix: .asciz "head "
wc_prefix: .asciz "wc "
od_prefix: .asciz "od "
hexdump_prefix: .asciz "hexdump "
type_prefix: .asciz "type "
rm_prefix: .asciz "rm "
mv_prefix: .asciz "mv "
util_help: .asciz "uname [-a]  mem  dir  cls  type PATH\r\nhead PATH (10 lines)  wc PATH (lines words bytes)\r\nod PATH / hexdump PATH (first 256 bytes, hex)\r\nrm NAME  mv OLD NEW (write-enabled media only)\r\n"
mem_text: .asciz "0000-01FF zero page/stack; 0200-1DFF kernel\r\n1E00-1FFF shell; 2000-FEFF app; FF00-FFFF reserved\r\n64 KiB separate XRAM; not a free-memory counter.\r\n"
util_file_usage: .asciz "Usage: head|wc|od|hexdump PATH\r\n"
dump_limit: .asciz "\r\n[256-byte display limit]\r\n"
