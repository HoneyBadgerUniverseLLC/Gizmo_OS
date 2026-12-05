.set GIZMO_ABI_MAJOR, 1
.set GIZMO_APP_BASE, 0x2000
.set GIZMO_GET_VERSION, 0x01
.set GIZMO_PUTCHAR, 0x02
.set GIZMO_GETCHAR, 0x03
.set GIZMO_FILE_CREATE, 0x04
.macro GIZMO_CALL number
    lda #\number
    brk
    .byte 0
.endm
