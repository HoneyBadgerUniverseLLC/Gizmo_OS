; Gizmo OS sample 6502 assembly application.
;
; The LLVM-MOS crt0 provides _start and calls main, so this file only
; implements main. It writes "HI" to the console through the RIA transmit
; register ($FFE1) and exits through the RIA operation latch ($FFEF) with
; RIA_OP_EXIT ($FF), jumping to the spin address ($FFF1) that runs it.

    .section .text
    .global main

main:
    lda #'H'
    sta $FFE1
    lda #'I'
    sta $FFE1
    lda #10
    sta $FFE1
    lda #$FF          ; RIA_OP_EXIT
    sta $FFEF         ; RIA.op
    jmp $FFF1         ; RIA.spin runs the operation
