;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; math.s -- multiply with quarter squares, divide, sine (math64.h)

        .setcpu "6502"
        .export _mul16_8, _div_small, _div_frac, _m_sin, _m_cos
        .exportzp _m_a, _m_b, _m_ang
        .export umul8, divide, dmg_times_y, _rng, _rng_to, _rng_s
        .exportzp plo
        .import _un_dmg
        .import _sq_lo, _sq_hi, _sin_quarter
        .assert <_sq_lo = 0 && <_sq_hi = 0, lderror, "umul8 needs pages"

.segment "ZPVARS": zeropage
_m_a:   .res 2
_m_b:   .res 2
_m_ang: .res 2
ta:     .res 1
tb:     .res 1
plo:    .res 1
r0:     .res 1
r1:     .res 1
fold:   .res 1

.segment "HICODE2"

; A * Y -> A high, plo low, Y as it was. a*b = f(a+b) - f(|a-b|),
; f(n) = n*n/4. The tables begin a page
.proc umul8
        sta @lo+1               ; f(a + Y)
        sta @hi+1
        sty tb
        sec
        sbc tb
        bcs @diff
        eor #$FF
        adc #1
        sec
@diff:  tax
@lo:    lda _sq_lo,y
        sbc _sq_lo,x
        sta plo
@hi:    lda _sq_hi,y
        sbc _sq_hi,x
        rts
.endproc

; u16 mul16_8(void)
.proc _mul16_8
        lda _m_a
        ldy _m_b
        jsr umul8
        sta r0                  ; (al * bl) >> 8
        lda #0
        sta r1
        lda _m_a+1
        beq @noah
        ldy _m_b
        jsr umul8
        tax
        lda plo
        clc
        adc r0
        sta r0
        txa
        adc #0
        sta r1
@noah:  lda _m_b+1
        beq @done
        ldy _m_a
        jsr umul8
        tax
        lda plo
        clc
        adc r0
        sta r0
        txa
        adc r1
        sta r1
        lda _m_a+1
        beq @done
        ldy _m_b+1
        jsr umul8
        lda plo
        clc
        adc r1
        sta r1
@done:  lda r0
        ldx r1
        rts
.endproc

; u8 div_small(void): 8 quotient bits, r1:r0 = remainder
.proc _div_small
        lda _m_a+1
        sta r0
        lda #0
        sta r1
        lda _m_a
        sta plo
        ldy #8
@bit:   asl plo
        rol r0
        rol r1
        lda r0
        sec
        sbc _m_b
        tax
        lda r1
        sbc _m_b+1
        bcc @next
        sta r1
        stx r0
        inc plo
@next:  dey
        bne @bit
        lda plo
        ldx #0
        rts
.endproc

; u16 div_frac(void): 9 quotient bits, r1:r0 = remainder
.proc _div_frac
        lda _m_a
        sta r0
        lda _m_a+1
        sta r1
        lda #0
        sta plo
        ldx #0
        ldy #9
@bit:   lda r0
        sec
        sbc _m_b
        pha
        lda r1
        sbc _m_b+1
        bcc @less
        sta r1
        pla
        sta r0
        bcs @shift              ; a 1 bit
@less:  pla
        clc
@shift: rol plo
        bcc :+
        inx                     ; bit 8: m_a = m_b
:       asl r0
        rol r1
        dey
        bne @bit
        lda plo
        rts
.endproc

.proc _m_cos
        lda _m_ang
        ldy _m_ang+1
        clc
        tya
        adc #$40
        tay
        lda _m_ang
        jmp sine
.endproc

.proc _m_sin
        lda _m_ang
        ldy _m_ang+1
.endproc                        ; falls through
; Y:A = angle. Uses its top 10 bits: a quarter and 256 steps in it.
.proc sine
        sty fold
        asl a
        tax
        tya
        rol a
        sta tb                  ; bits 7-1 of the step are now in A
        txa
        asl a
        lda tb
        rol a                   ; A = angle bits 13-6
        ldy #0
        bit fold
        bvc @even               ; bit 14: the falling half of a half circle
        eor #$FF
        clc
        adc #1
        beq @full
@even:  tax
        lda _sin_quarter,x
        sta tb+0
        tay
        beq @zero
        sty r1
        lda _m_a
        jsr umul8
        sta r0
        ldy r1
        lda _m_a+1
        jsr umul8
        tax
        lda plo
        clc
        adc r0
        bcc :+
        inx
:       jmp @sign
@zero:  tax
        rts
@full:  lda _m_a
        ldx _m_a+1
@sign:  bit fold
        bpl @done
        eor #$FF                ; the lower half circle
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
@done:  rts
.endproc

; m_a = m_a / A, remainder in A. Keeps X
.proc divide
        sta ta
        ldy #16
        lda _m_a+1
        cmp ta
        lda #0
        bcs @bit
        ldy #8                  ; the first 8 bits are 0
        lda _m_a+1
        pha
        lda _m_a
        sta _m_a+1
        lda #0
        sta _m_a
        pla
@bit:   asl _m_a
        rol _m_a+1
        rol a
        bcs @sub
        cmp ta
        bcc @next
@sub:   sbc ta
        inc _m_a
@next:  dey
        bne @bit
        rts
.endproc

; m_a = un_dmg * Y (16 bits)
.proc dmg_times_y
        sty r1
        lda _un_dmg
        jsr umul8
        sta _m_a+1
        lda plo
        sta _m_a
        lda _un_dmg+1
        ldy r1
        jsr umul8
        lda plo
        clc
        adc _m_a+1
        sta _m_a+1
        rts
.endproc

; u8 rng(void), u8 __fastcall__ rng_to(u8 n)
.proc _rng
        lda _rng_s+1
        lsr a
        lda _rng_s
        ror a
        eor _rng_s+1
        sta _rng_s+1
        ror a
        eor _rng_s
        sta _rng_s
        eor _rng_s+1
        sta _rng_s+1
        ldx #0
        rts
.endproc

.proc _rng_to
        sta _m_b
        jsr _rng
        stx _m_b+1
        sta _m_a
        stx _m_a+1
        jmp _mul16_8
.endproc

.segment "BSS"
_rng_s: .res 2
