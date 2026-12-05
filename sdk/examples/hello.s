.include "gizmo.inc"
.section .text,"ax",@progbits
.global _app_start
_app_start:
    ldy #0
loop:
    lda message,y
    beq done
    tax
    GIZMO_CALL GIZMO_PUTCHAR
    iny
    bra loop
done:
    lda #0
    rts
message: .asciz "Hello from a native GizmoOS application!\r\n"
