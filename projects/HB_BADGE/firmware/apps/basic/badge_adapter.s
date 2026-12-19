; SPDX-License-Identifier: GPL-3.0-only
; Badge monitor adapter for the writable HB BASIC interpreter.
.import GZ_ENTRY
.import __HBBZP_LOAD__, __HBBZP_RUN__, __HBBZP_SIZE__
.import __HBBENTRY_LOAD__, __HBBENTRY_RUN__, __HBBENTRY_SIZE__
.import __HBBCODE_LOAD__, __HBBCODE_RUN__, __HBBCODE_SIZE__
.import __HBBP1_LOAD__, __HBBP1_RUN__, __HBBP1_SIZE__
.export badge_basic_putc, badge_basic_getc, badge_basic_exit

basic_src = $15
basic_dst = $17
basic_len = $19

.macro basic_copy_segment load, run, size
    lda #<load
    sta basic_src
    lda #>load
    sta basic_src+1
    lda #<run
    sta basic_dst
    lda #>run
    sta basic_dst+1
    lda #<size
    sta basic_len
    lda #>size
    sta basic_len+1
    jsr basic_copy
.endmacro

basic_entry:
    ; Detect 32 KiB without modifying any other application's workspace.
    lda $3fff
    sta $13
    lda $7fff
    sta $14
    lda #$55
    sta $3fff
    lda #$aa
    sta $7fff
    ldx #0
    lda $7fff
    cmp #$aa
    bne basic_probe_done
    lda $3fff
    cmp #$55
    bne basic_probe_done
    inx
basic_probe_done:
    lda $14
    sta $7fff
    lda $13
    sta $3fff
    txa
    beq basic_small
    basic_copy_segment __HBBZP_LOAD__, __HBBZP_RUN__, __HBBZP_SIZE__
    basic_copy_segment __HBBENTRY_LOAD__, __HBBENTRY_RUN__, __HBBENTRY_SIZE__
    basic_copy_segment __HBBCODE_LOAD__, __HBBCODE_RUN__, __HBBCODE_SIZE__
    basic_copy_segment __HBBP1_LOAD__, __HBBP1_RUN__, __HBBP1_SIZE__
    jmp GZ_ENTRY
basic_small:
    ldx #0
basic_small_loop:
    lda basic_ram_msg,x
    beq basic_small_done
    phx
    jsr putc
    plx
    inx
    bra basic_small_loop
basic_small_done:
    rts
basic_ram_msg: .byte "BASIC needs 32 KiB RAM",13,10,0

basic_copy:
    ldy #0
basic_copy_next:
    lda basic_len
    ora basic_len+1
    beq basic_copy_done
    lda (basic_src),y
    sta (basic_dst),y
    inc basic_src
    bne :+
    inc basic_src+1
:
    inc basic_dst
    bne :+
    inc basic_dst+1
:
    lda basic_len
    bne :+
    dec basic_len+1
:
    dec basic_len
    bra basic_copy_next
basic_copy_done:
    rts

badge_basic_putc:
    php
    pha
    phx
    phy
    and #$7f
    jsr putc
    ply
    plx
    pla
    plp
    rts
badge_basic_getc:
    phx
    phy
    jsr getbyte
    ply
    plx
    cmp #0
    rts
badge_basic_exit:
    jmp reset
