.setcpu "65C02"
.segment "CODE"
reset:
    sei
    cld
    ldx #$ff
    txs
    ; Idle serial high, select first digit, demonstrate segment A.
    lda #$88
    sta $80fd
idle:
    bra idle
irq:
    rti
.segment "VECTORS"
.word irq, reset, irq
