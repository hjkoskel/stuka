;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; dust.s -- dirt thrown up by bullets (effects64.h): one or two pixels a
; tick, flying apart; and puffs of smoke in the air: flak, a burning
; aircraft. Reference: host/units_host.c

        .setcpu "6502"
        .export _dust_start, _dust_new, _dust_age, _dust_draw, _puff_new
        .import _ov_dot, ov_puff
        .importzp _g_x, _g_y

N       = 8
PUFFS   = 8

.segment "PAGE2"
xl:     .res N
xh:     .res N
yl:     .res N
yh:     .res N
age:    .res N
nxt:    .res 1
at:     .res 1
pf_xl:  .res PUFFS
pf_xh:  .res PUFFS
pf_yl:  .res PUFFS
pf_yh:  .res PUFFS
pf_left: .res PUFFS             ; ticks, 0: free
pf_nxt: .res 1

.segment "RODATA"
side:   .byte 0, 2, 0, 3, 0, 4, 0, 0
up:     .byte 0, 0, 2, 1, 4, 2, 6, 7

.segment "CODE"

.segment "START"
.proc _dust_start
        lda #0
        ldx #N-1
:       sta age,x
        sta pf_left,x           ; as many
        dex
        bpl :-
        sta nxt
        sta pf_nxt
        rts
.endproc

.segment "CODE"

; void __fastcall__ puff_new(u8 ticks): up to 31, at g_x, g_y
.proc _puff_new
        ldx pf_nxt
        sta pf_left,x
        lda _g_x
        sta pf_xl,x
        lda _g_x+1
        sta pf_xh,x
        lda _g_y
        sta pf_yl,x
        lda _g_y+1
        sta pf_yh,x
        inx
        txa
        and #PUFFS-1
        sta pf_nxt
        rts
.endproc

; at g_x, g_y
.proc _dust_new
        ldx nxt
        lda _g_x
        sta xl,x
        lda _g_x+1
        sta xh,x
        lda _g_y
        sta yl,x
        lda _g_y+1
        sta yh,x
        lda #1
        sta age,x
        inx
        txa
        and #N-1
        sta nxt
        rts
.endproc

.proc _dust_age
        ldx #N-1
@loop:  lda age,x
        beq @next
        clc
        adc #1
        and #7
        sta age,x
@next:  lda pf_left,x
        beq :+
        dec pf_left,x
:       dex
        bpl @loop
        rts
.endproc

.proc _dust_draw
        ldx #N-1
@loop:  ldy age,x
        beq @next
        stx at
        lda yl,x
        sec
        sbc up,y
        sta _g_y
        lda yh,x
        sbc #0
        sta _g_y+1
        lda xl,x
        sec
        sbc side,y
        sta _g_x
        lda xh,x
        sbc #0
        sta _g_x+1
        jsr _ov_dot
        ldx at
        ldy age,x
        lda side,y
        beq @next
        clc
        adc xl,x
        sta _g_x
        lda xh,x
        adc #0
        sta _g_x+1
        jsr _ov_dot
        ldx at
@next:  dex
        bpl @loop
        ldx #PUFFS-1
@puff:  lda pf_left,x
        beq @none
        stx at
        ldy pf_xl,x
        sty _g_x
        ldy pf_xh,x
        sty _g_x+1
        ldy pf_yl,x
        sty _g_y
        ldy pf_yh,x
        sty _g_y+1
        jsr ov_puff
        ldx at
@none:  dex
        bpl @puff
        rts
.endproc
