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

; Forward-only coprocessor trial: write op,len,args to XRAM $F000.
; Mailbox $FFE3 command $20, busy bit 7. Status 0 means transmitted only.
; Response $F100 is length 2 followed by request id, little endian.
.set GIZMO_CP_SUBMIT, 0x20
.set GIZMO_CP_CAPS, 1
.set GIZMO_CP_MUL32, 2
.set GIZMO_CP_DOT16, 3
.set GIZMO_CP_FMUL, 4
.set GIZMO_CP_SHA256, 5
.set GIZMO_CP_CRC32, 6
.set GIZMO_CP_RAM_WRITE, 7
.set GIZMO_CP_RAM_READ, 8
