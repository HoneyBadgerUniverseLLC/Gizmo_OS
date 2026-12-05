; Optional USR(x) = VGA binary32 square. Separate local build.
; FAC has a 24-bit normalized mantissa, exponent bias 129.
; IEEE binary32 exponent bias 127. Reject out-of-range/subnormal values
; instead of silently changing BASIC's numerical semantics.
.importzp FAC1_e, FAC1_1, FAC1_2, FAC1_3, FAC1_s, FAC1_r, FAC1_o, Dtypef
reqlo = $fc81
reqhi = $fc82
fp0 = $fc83
fp1 = $fc84
fp2 = $fc85
fp3 = $fc86
rwdata = $ffe4
rwstep = $ffe5
rwaddr = $ffe6
ctl = $ffe3

V_USR:
    bit Dtypef
    bpl :+
    jmp cp_error
:
    stz fp0
    stz fp1
    stz fp2
    stz fp3
    lda FAC1_e
    beq cp_send
    cmp #3
    bcs :+
    jmp cp_error
:
    sec
    sbc #2
    ; IEEE exponent bit zero -> bit 7 of third byte, remaining bits -> high.
    lsr a
    sta fp3
    lda FAC1_s
    and #$80
    ora fp3
    sta fp3
    lda FAC1_1
    and #$7f
    bcc cp_exp_even
    ora #$80
cp_exp_even:
    sta fp2
    lda FAC1_2
    sta fp1
    lda FAC1_3
    sta fp0
cp_send:
    lda #1
    sta rwstep
    stz rwaddr
    lda #$f0
    sta rwaddr+1
    lda #4
    sta rwdata
    lda #8
    sta rwdata
    ldy #2
cp_operands:
    ldx #0
cp_arg:
    lda fp0,x
    sta rwdata
    inx
    cpx #4
    bne cp_arg
    dey
    bne cp_operands
    lda #$20
    jsr cp_cmd
    beq :+
    jmp cp_error
:
    jsr cp_resp
    lda rwdata
    cmp #2
    beq :+
    jmp cp_error
:
    lda rwdata
    sta reqlo
    lda rwdata
    sta reqhi
    ; Bound the number of poll commands even on incompatible firmware.
    ldy #0
    ldx #0
cp_fetch:
    lda #$21
    jsr cp_cmd
    beq cp_received
    cmp #13
    beq :+
    jmp cp_error
:
    inx
    bne cp_fetch
    iny
    bne cp_fetch
cp_error:
    jmp LAB_FCER
cp_received:
    jsr cp_resp
    lda rwdata
    cmp #8
    beq :+
    jmp cp_error
:
    lda rwdata
    cmp reqlo
    beq :+
    jmp cp_error
:
    lda rwdata
    cmp reqhi
    beq :+
    jmp cp_error
:
    lda rwdata
    cmp #4
    beq :+
    jmp cp_error
:
    lda rwdata
    beq :+
    jmp cp_error
:
    lda rwdata
    sta fp0
    lda rwdata
    sta fp1
    lda rwdata
    sta fp2
    lda rwdata
    sta fp3
    ; No negative, NaN, infinity or subnormal result accepted.
    bpl :+
    jmp cp_error
:
    asl a
    ldx fp2
    bpl cp_result_even
    ora #1
cp_result_even:
    beq cp_zero
    cmp #254
    bcc :+
    jmp cp_error
:
    clc
    adc #2
    sta FAC1_e
    lda fp2
    ora #$80
    sta FAC1_1
    lda fp1
    sta FAC1_2
    lda fp0
    sta FAC1_3
    stz FAC1_s
    stz FAC1_r
    stz FAC1_o
    rts
cp_zero:
    lda fp2
    and #$7f
    ora fp1
    ora fp0
    beq :+
    jmp cp_error
:
    ; Refuse a zero result for a nonzero input: underflow.
    lda FAC1_e
    beq :+
    jmp cp_error
:
    stz FAC1_1
    stz FAC1_2
    stz FAC1_3
    stz FAC1_s
    stz FAC1_r
    stz FAC1_o
    rts
cp_resp:
    lda #1
    sta rwstep
    stz rwaddr
    lda #$f1
    sta rwaddr+1
    rts
cp_cmd:
    sta ctl
cp_busy:
    lda ctl
    bmi cp_busy
    rts
