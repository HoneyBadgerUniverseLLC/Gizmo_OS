.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    ldy #0
next:
    lda message,y
    beq done
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra next
done:
    lda #0
    rts
message:
    .asciz "GizmoOS native applications\r\nHELLO.BIN  - SDK example\r\nHEX.BIN    - Hex digit to binary\r\nNIM.BIN    - Take-away game\r\nNOTES.BIN  - Console scratchpad\r\nRun with: run NAME.BIN\r\n"
