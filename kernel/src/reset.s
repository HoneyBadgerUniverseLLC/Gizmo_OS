; Independent 65C02 kernel: reset, console and a versioned BRK system-call
; dispatcher.
;
; Console ABI v1: $FFE0 READY (bit 7 TX ready, bit 6 RX ready), $FFE1 TX data,
; $FFE2 RX data.
;
; System-call ABI v1: execute BRK with the call number in A. Arguments are
; passed in X and Y, results returned in A (and X for 16-bit values). The
; dispatcher distinguishes BRK from a hardware IRQ by the B flag in the
; stacked processor status.
;
; Calls: 0x01 GET_VERSION -> X:A = 0x0100 (version 1.0)
;        0x02 PUTCHAR    -> X = character to write to the console
;        0x03 GETCHAR    -> A = next console byte (waits)
;        unknown         -> A = 0xFF
.section .text,"ax",@progbits
.global _start

_start:
    sei
    cld
    ldx #$ff
    txs
    ldx #0
print_banner:
    lda banner,x
    beq start_shell
    jsr putc
    inx
    bra print_banner

start_shell:
    jmp shell_start

; putc: send A on the console, waiting while TX is not ready. Preserves A, X.
putc:
    pha
putc_wait:
    lda $ffe0
    bpl putc_wait
    pla
    sta $ffe1
    rts

; IRQ/BRK entry. Stack at entry (top first): P, PC_hi, PC_lo. Save A, X, Y,
; then use X as a stack-relative base to reach the stacked P and the saved
; registers.
irq_brk:
    pha
    txa
    pha
    tya
    pha
    tsx
    lda $0104,x         ; stacked P
    and #$10            ; B flag: set for BRK, clear for hardware IRQ
    bne dispatch_brk
    jmp irq_done        ; hardware IRQ: nothing enabled yet, just return

dispatch_brk:
    lda $0103,x         ; syscall number (saved A)
    cmp #$01
    bne not_version
    lda #$01
    sta $0102,x         ; X (high) = 0x01
    lda #$00
    sta $0103,x         ; A (low)  = 0x00
    jmp irq_done
not_version:
    cmp #$02
    bne not_putchar
    lda $0102,x         ; character (saved X)
    jsr putc
    jmp irq_done
not_putchar:
    cmp #$03
    bne not_getchar
sys_getchar:
    lda $ffe0
    and #$40
    beq sys_getchar
    lda $ffe2
    sta $0103,x         ; return character in A
    jmp irq_done
not_getchar:
    cmp #$04
    bne sys_unknown
    ; X:Y points to a complete 215-byte create request in app SRAM.
    ; X is the interrupt frame pointer, not the caller's X.
    lda $0102,x
    sta $10
    lda $0101,x
    sta $11
    cmp #$20
    bcc file_range
    cmp #$2f
    bcc file_copy
    bne file_range
    lda $10
    cmp #$2a
    bcs file_range
file_copy:
    ldy #13
    lda ($10),y
    cmp #201
    bcs file_range
    iny
    lda ($10),y
    bne file_range
    lda #1
    sta $ffe5
    lda #0
    sta $ffe6
    lda #$f0
    sta $ffe7
    ldy #0
file_copy_loop:
    lda ($10),y
    sta $ffe4
    iny
    cpy #215
    bne file_copy_loop
    lda #6
    sta $ffe3
file_wait:
    lda $ffe3
    bmi file_wait
    and #$7f
    sta $0103,x
    jmp irq_done
file_range:
    lda #5
    sta $0103,x
    jmp irq_done
sys_unknown:
    lda #$ff
    sta $0103,x
irq_done:
    pla
    tay
    pla
    tax
    pla
    rti

nmi_stub:
    rti

banner:
    .asciz "GizmoOS native kernel\r\n"

.section .vectors,"a",@progbits
    .word nmi_stub
    .word _start
    .word irq_brk
