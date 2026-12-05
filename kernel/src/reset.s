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
    beq console_loop
    jsr putc
    inx
    bra print_banner

; Echo loop implemented entirely through the system-call layer, proving the
; BRK dispatcher carries real console traffic.
console_loop:
    lda #$03            ; GETCHAR
    brk
    .byte $00           ; 65C02 BRK signature byte
    cmp #$0d
    beq newline
    tax                 ; X = character
    lda #$02            ; PUTCHAR
    brk
    .byte $00           ; 65C02 BRK signature byte
    bra console_loop
newline:
    ldx #$0d
    lda #$02
    brk
    .byte $00           ; 65C02 BRK signature byte
    ldx #$0a
    lda #$02
    brk
    .byte $00           ; 65C02 BRK signature byte
    bra console_loop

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
    bne sys_unknown
sys_getchar:
    lda $ffe0
    and #$40
    beq sys_getchar
    lda $ffe2
    sta $0103,x         ; return character in A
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
