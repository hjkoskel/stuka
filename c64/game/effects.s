;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; effects.s -- explosions, fires and the home field's flag on sprites 2-7
; (effects64.h).
; Reference: host/effects_host.c

        .setcpu "6502"
        .export _fx_draw, _boom_age, _fire_age
        .export _bo_xl, _bo_xh, _bo_yl, _bo_yh, _bo_age, _bo_big
        .export _fr_xl, _fr_xh, _fr_yl, _fr_yh, _fr_life
        .export _fx_boom, _fx_fire, _fx_dust, _fx_puff, _fx_shake, _fx_shake_dy
        .export _flag_x, _flag_y
        .export _fx_tick, _fx_busy, _fx_burning, _fx_shaking, _fx_light
        .import _pend, _fx_slots, _spr_fx, _sprites_fx, _view_dark
        .import _ov_smoke, _ov_phase, _dust_draw, _dust_new, _dust_age, _puff_new, _g_tick
        .importzp _g_x, _g_y, _view_x, _view_y, _ov_role

BOOMS   = 4
FIRES   = 8
P_EN    = 31                    ; as in view.h
P_MSB   = 32
P_BIG   = 33
P_XY    = 34
P_MC    = 50
P_COL   = 51
PTR     = 192                   ; sprite pointer of the first frame
FIRE    = 6
CROSS   = 30                    ; the flag is behind it
FLAG    = $F7C0                 ; its picture
WATER   = $A000+83              ; mission64.h: the first character of waves,
WAVES   = $C800+$300            ; the last one is LAND-1: all in this page
LAND    = 116

.segment "ZPVARS": zeropage
k:      .res 1
frame:  .res 1
big:    .res 1
slot:   .res 1
sx:     .res 2

.segment "FLIGHT"               ; they count when fr_life is not 0
_fr_xl: .res FIRES
_fr_xh: .res FIRES
_fr_yl: .res FIRES
_fr_yh: .res FIRES

.segment "BSS"
_bo_xl: .res BOOMS
_bo_xh: .res BOOMS
_bo_yl: .res BOOMS
_bo_yh: .res BOOMS
_bo_age: .res BOOMS             ; 0: free
_bo_big: .res BOOMS             ; 0 or 1
_fr_life: .res FIRES
_fx_busy: .res 1
_fx_burning: .res 1
_fx_shaking: .res 1
_fx_light: .res 1
_flag_x: .res 2
_flag_y: .res 2

.segment "RODATA"
; by size: small, big
left:   .byte 31 - 12, 31 - 24
up:     .byte 10, 20
above:  .byte <(1 - 21), <(1 - 42)      ; the first y that shows something
lowest: .byte 158 - 21, 158 - 42        ; never into the HUD
over:   .byte 13, 19
third:  .byte 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5
bit_:   .byte 4, 8, 16, 32, 64, 128

.segment "CODE"

; void __fastcall__ fx_boom(u8 big), at g_x, g_y: takes a free place, or
; the oldest explosion's
.proc _fx_boom
        sta big
        lda #0
        sta frame
        ldx #BOOMS-1
        ldy #0
@find:  lda _bo_age,x
        sec
        sbc #1                  ; free: 255
        cmp frame
        bcc @next
        sta frame
        txa
        tay
@next:  dex
        bpl @find
        lda _g_x
        sta _bo_xl,y
        lda _g_x+1
        sta _bo_xh,y
        lda _g_y
        sta _bo_yl,y
        lda _g_y+1
        sta _bo_yh,y
        lda #1
        sta _bo_age,y
        lda #20
        sta _fx_busy
        lda big
        sta _bo_big,y
        beq done
        lda #4
.endproc

; void __fastcall__ fx_shake(u8 ticks)
.proc _fx_shake
        cmp _fx_shaking
        bcc done
        sta _fx_shaking
.endproc
done:   rts

; void __fastcall__ fx_fire(u8 life4), at g_x, g_y: takes the place of the
; one that ends first
.proc _fx_fire
        pha
        lda #255
        sta frame
        ldx #FIRES-1
        ldy #0
@find:  lda _fr_life,x
        cmp frame
        beq @take
        bcs @next
@take:  sta frame
        txa
        tay
@next:  dex
        bpl @find
        lda _g_x
        sta _fr_xl,y
        lda _g_x+1
        sta _fr_xh,y
        lda _g_y
        sta _fr_yl,y
        lda _g_y+1
        sta _fr_yh,y
        pla
        sta _fr_life,y
        cmp _fx_burning
        bcc done
        sta _fx_burning
        rts
.endproc

; void fx_dust(void), void __fastcall__ fx_puff(u8 ticks), at g_x, g_y
.proc _fx_dust
        jsr _dust_new
        lda #9
.endproc
busy:   cmp _fx_busy
        bcc done
        sta _fx_busy
        rts
.proc _fx_puff
        pha
        jsr _puff_new
        pla
        jmp busy
.endproc

; s8 fx_shake_dy(void)
.proc _fx_shake_dy
        ldx #0
        lda _fx_shaking
        beq @out
        lda _g_tick
        lsr a
        lda #2
        bcs @out
        lda #<-2
        dex
@out:   rts
.endproc

light:  .byte 0, 9, 2, 0, 0, 11, 15     ; brown, red; grey, light grey

; void fx_tick(void)
.proc _fx_tick
        lda _fx_shaking
        beq :+
        dec _fx_shaking
:       ldx _fx_light
        txa
        and #3
        beq :+
        dec _fx_light
        dex
        lda light,x
        sta $D020
:       lda _fx_busy
        beq :+
        dec _fx_busy
        jsr _boom_age
        jsr _dust_age
:       lda _g_tick
        and #3
        bne @out
        lda _fx_burning
        beq :+
        dec _fx_burning
        jsr _fire_age
:       lda _g_tick
        and #7
        bne @out
        ldx _ov_phase
        inx
        txa
        and #7
        sta _ov_phase
@out:                           ; falls through
.endproc
; the river: one character of waves each tick. A row of waves repeats itself
; every 4 px, so it goes round in its byte, and every other row the other way.
; The rows of sky, soil and light around them do not change by that
.proc waves
        lda _g_tick
        and #7
        clc
        adc WATER
        cmp #LAND
        bcs @out
        asl a                   ; * 8, in the page
        asl a
        asl a
        tax
        lda WAVES+1,x
        lsr a
        ror WAVES+1,x
        lsr a
        ror WAVES+1,x
        lda WAVES+3,x
        asl a
        rol WAVES+3,x
        asl a
        rol WAVES+3,x
        lda WAVES+5,x
        lsr a
        ror WAVES+5,x
        lsr a
        ror WAVES+5,x
        lda WAVES+7,x
        asl a
        rol WAVES+7,x
        asl a
        rol WAVES+7,x
@out:   rts
.endproc

.proc _boom_age
        ldx #BOOMS-1
@loop:  lda _bo_age,x
        beq @next
        clc
        adc #1
        ldy _bo_big,x
        cmp over,y
        bne :+
        lda #0
:       sta _bo_age,x
@next:  dex
        bpl @loop
        rts
.endproc

.proc _fire_age
        ldx #FIRES-1
@loop:  lda _fr_life,x
        beq @next
        dec _fr_life,x
@next:  dex
        bpl @loop
        rts
.endproc

.proc _fx_draw
        lda #0
        sta slot
        ldx _view_dark          ; fighters_draw() has cleared the rest
        cpx #4
        bne :+
        sta _pend+P_EN
        rts

:       lda _fx_busy
        beq fires
        ldx #0
boom:   ldy _bo_age,x
        beq @next
        stx k
        dey
        lda _bo_big,x
        sta big
        bne @big
        tya
        lsr a
        bpl @frame              ; always
@big:   lda third,y
@frame: sta frame
        lda _bo_xl,x
        sta _g_x
        lda _bo_xh,x
        sta _g_x+1
        lda _bo_yl,x
        sta _g_y
        lda _bo_yh,x
        sta _g_y+1
        jsr sprite
        ldx k
@next:  inx
        cpx #BOOMS
        bne boom

fires:  lda _fx_burning
        beq dust
        ldx #0
fire:   lda _fr_life,x
        beq @next
        lda _fr_xl,x            ; near the view? x + 64: 0-511
        sta _g_x
        sec
        sbc _view_x
        tay
        lda _fr_xh,x
        sta _g_x+1
        sbc _view_x+1
        sta sx
        tya
        clc
        adc #64
        lda sx
        adc #0
        cmp #2
        bcs @next
        stx k
        lda _g_tick
        lsr a
        lsr a
        eor k
        and #1
        ora #FIRE
        sta frame
        lda #0
        sta big
        lda #8
        jsr higher
        jsr sprite
@smoke: lda #14
        jsr higher
        jsr _ov_smoke
        ldx k
@next:  inx
        cpx #FIRES
        bne fire

dust:   lda _fx_busy
        beq flag
        lda #2                  ; OV_LIGHT
        sta _ov_role
        jsr _dust_draw

flag:   ldx slot                ; two sprites, or none
        stx k
        inx
        cpx _fx_slots
        bcs @none
        ldx #1
:       lda _flag_x,x
        sta _g_x,x
        lda _flag_y,x
        sta _g_y,x
        dex
        bpl :-
        inx
        stx big
        lda #CROSS
        sta frame
        jsr sprite
        ldy k
        cpy slot
        beq @none               ; out of the view
        lda #0                  ; black, fine pixels
        sta _pend+P_COL,y
        lda bit_,y
        eor _pend+P_MC
        sta _pend+P_MC
        inc frame
        jsr sprite
        ldy k
        lda #1                  ; white; the red one is shared
        sta _pend+P_COL+1,y
        lda _g_tick             ; the free end a pixel down, and up again
        and #4
        beq :+
        lda #$FF
:       sta FLAG+20*3+2
        eor #$FF
        sta FLAG+7*3+2
@none:  jmp _sprites_fx

higher: sta sx                  ; g_y = A px above the fire
        ldx k
        lda _fr_yl,x
        sec
        sbc sx
        sta _g_y
        lda _fr_yh,x
        sbc #0
        sta _g_y+1
        rts
.endproc

; a frame in the next free sprite, if there is one, centred at g_x, g_y
.proc sprite
        lda slot
        cmp _fx_slots
        bcc :+
        rts
:       ldx big
        lda _g_x
        sec
        sbc _view_x
        tay
        lda _g_x+1
        sbc _view_x+1
        sta sx+1
        tya
        clc
        adc left,x
        sta sx
        lda sx+1
        adc #0
        sta sx+1
        beq @y
        cmp #1
        bne @out
        lda sx
        cmp #<344
        bcs @out

@y:     lda _g_y
        sec
        sbc _view_y
        tay
        lda _g_y+1
        sbc _view_y+1
        pha
        tya
        sec
        sbc up,x
        tay
        pla
        sbc #0
        beq @inside
        cmp #$FF
        bne @out
        tya                     ; partly above the view
        cmp above,x
        bcc @out
        bcs @put
@inside:
        tya
        cmp lowest,x
        bcc @put
        cmp #140
        bcs @out
        lda lowest,x
@put:   clc
        adc #54
        pha
        lda slot
        asl a
        tay
        pla
        sta _pend+P_XY+5,y
        lda sx
        sta _pend+P_XY+4,y
        ldy slot
        lda sx+1
        beq :+
        lda bit_,y
        ora _pend+P_MSB
        sta _pend+P_MSB
:       txa
        beq :+
        lda bit_,y
        ora _pend+P_BIG
        sta _pend+P_BIG
:       lda bit_,y
        ora _pend+P_EN
        sta _pend+P_EN
        lda frame
        ora #PTR
        sta _spr_fx,y
        lda #8                  ; orange
        sta _pend+P_COL,y
        inc slot
@out:   rts
.endproc
