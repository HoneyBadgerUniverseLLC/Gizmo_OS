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

; Life acceleration v1 (VGA core 1). The board lives in the worker arena,
; packed row-major: cell (x,y) is bit (x&7) of byte y*stride+(x>>3), LSB
; first. Upload with CP_RAM_WRITE, run CP_LIFESTEP, read the new rows back
; with CP_RAM_READ. CP_LIFE_CAPS reports version and limits; an older worker
; answers status 2 (unknown operation), which the caller must treat as
; "keep the local engine". Life args: version,width,height,flags(bit0 wrap),
; rule(0=B3/S23,1=B36/S23),src u16,dst u16,stride u16. Result: population
; u32, changed cells u32, FNV-1a of the produced rows u32.
.set GIZMO_CP_LIFESTEP, 9
.set GIZMO_CP_LIFE_CAPS, 10

; Optional return-capable mailbox: fetch after submit, without overwriting
; other callers' pending jobs. 13 pending,14 expired,15 occupied,16 empty.
; Fetch success response: length,id low,id high,op,worker status,data.
.set GIZMO_CP_FETCH, 0x21
.set GIZMO_CP_WAIT, 13
.set GIZMO_CP_TIMEOUT, 14
.set GIZMO_CP_OCCUPIED, 15
.set GIZMO_CP_EMPTY, 16

; Optional outbound network ABI: XRAM F000 request / F100 response.
.set GIZMO_NET_STATUS, 0x30
.set GIZMO_NET_JOIN, 0x31
.set GIZMO_NET_LEAVE, 0x32
.set GIZMO_NET_CONNECT, 0x33
.set GIZMO_NET_SEND, 0x34
.set GIZMO_NET_RECV, 0x35
.set GIZMO_NET_CLOSE, 0x36
.set GIZMO_NET_CONNECTED, 0x37

; Optional TLS1 bench firmware only.
.set GIZMO_NET_CLOCK, 0x38
.set GIZMO_NET_TLS_CONNECT, 0x39

; Graphics service jobs use CP_SUBMIT/FETCH, not direct GPIO.
.set GIZMO_GFX_CAPS, 0x40
.set GIZMO_GFX_MODE, 0x41
.set GIZMO_GFX_CLEAR, 0x42
.set GIZMO_GFX_PIXEL, 0x43
.set GIZMO_GFX_RECT, 0x44
.set GIZMO_GFX_LINE, 0x45
.set GIZMO_GFX_PALETTE, 0x46
.set GIZMO_GFX_SPRITE, 0x47
.set GIZMO_GFX_PRESENT, 0x48
.set GIZMO_GFX_TEXT, 0x49
; Optional display diagnostics (gfx5 VGA firmware and later).
.set GIZMO_GFX_SELFTEST, 0x4a
.set GIZMO_GFX_STATS, 0x4b
.set GFX_STAT_PRESENTED, 0
.set GFX_STAT_DEFERRED, 1
.set GFX_STAT_PIO_STALL, 2
.set GFX_STAT_PLANE_SKEW, 3

; Optional local Wi-Fi profile service (persist1).
.set GIZMO_NET_JOIN_SAVE, 0x3a
.set GIZMO_NET_FORGET, 0x3b
.set GIZMO_NET_USE_SAVED, 0x3c

; Optional RIA stereo sound service.
.set GIZMO_AUDIO_CAPS, 0x50
.set GIZMO_AUDIO_NOTE, 0x51
.set GIZMO_AUDIO_MUTE, 0x52
.set GIZMO_AUDIO_MASTER, 0x53
.set GIZMO_AUDIO_STATUS, 0x54
