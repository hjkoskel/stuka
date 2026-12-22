;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; aim.s -- follows a falling bomb for the aiming aid (aim.h).
; Reference: host/aim_host.c

        .setcpu "6502"
        .export _aim_step, _am_x, _am_y, _am_xf, _am_yf, _am_vx, _am_vy, _am_g, _am_fine
        .export _aim_start, _aim_tick, _aim_draw, _opt_aim, _aim_shown, _aim_away
        .import _ground_y, _band_y, _opt_flags
        .import _fl_x, _fl_y, _fl_vx, _fl_vy, _fl_ground, _fd, _pl_dead
        .import _ar_centre, _ar_wings, _ar_rounds, _gun_speed, _gun_life
        .import _hud_message, _ov_dot2, _m_sin, _m_cos, angle, belly, push_x, push_y
        .importzp _in_keys, _m_a, _g_x, _g_y, _ov_role

STEPS   = 4
KEY_1   = $20                   ; hw.h
D_GUN   = 39                    ; PlaneData (tables.h)
GUN_BK37 = 1
NONE    = 255

.segment "ZPVARS": zeropage
nx:     .res 3                  ; the next place: fraction, px
ny:     .res 3
d:      .res 3
cnt:    .res 1

.segment "BSS"
_am_xf: .res 1
_am_x:  .res 2
_am_yf: .res 1
_am_y:  .res 2
_am_vx: .res 2
_am_vy: .res 2
_am_g:  .res 1
_am_fine: .res 1
_opt_aim: .res 1
_aim_shown: .res 1
_aim_away: .res 2
state:  .res 1                  ; 0 nothing, 1 falling
held:   .res 1
left:   .res 1
from_x: .res 2

.segment "RODATA"
s_on:   .asciiz "AIMING AID ON"
s_off:  .asciiz "AIMING AID OFF"

.segment "START"
; void aim_start(void)
.proc _aim_start
        ldx #0
        stx state
        stx _aim_shown
        inx
        stx held
        lda _opt_flags
        lsr a                   ; OPT_AID
        lsr a
        and #1
        sta _opt_aim
        rts
.endproc

.segment "CODE"

; d = the speed at V, with its sign, four times when not near the ground
.macro SPEED V
        .local plus, one
        ldx #0
        lda V
        sta d
        lda V+1
        bpl plus
        dex
plus:   sta d+1
        stx d+2
        ldy _am_fine
        bne one
        asl d
        rol d+1
        rol d+2
        asl d
        rol d+1
        rol d+2
one:
.endmacro

.macro ADD3 to, from
        clc
        lda from
        adc d
        sta to
        lda from+1
        adc d+1
        sta to+1
        lda from+2
        adc d+2
        sta to+2
.endmacro

; u8 aim_step(void)
.proc _aim_step
        lda #STEPS
        sta cnt
step:   SPEED _am_vx
        ADD3 nx, _am_xf
        SPEED _am_vy
        ADD3 ny, _am_yf
        lda _am_g               ; the speed grows on the way: 10 g in
        ldy _am_fine            ; 4 units, 1 g in one
        bne :+
        asl a
        asl a
        adc _am_g
        asl a
:       clc
        adc ny
        sta ny
        bcc :+
        inc ny+1
        bne :+
        inc ny+2
:       lda ny+1                ; above all ground?
        cmp _band_y
        lda ny+2
        sbc _band_y+1
        bmi go
        lda nx+1
        ldx nx+2
        jsr _ground_y
        sta d
        stx d+1
        lda ny+1
        cmp d
        lda ny+2
        sbc d+1
        bmi go
        lda _am_fine
        bne hit
        inc _am_fine            ; again, in small steps
        bne next                ; always
go:     ldx #2
:       lda nx,x
        sta _am_xf,x
        lda ny,x
        sta _am_yf,x
        dex
        bpl :-
        lda _am_g
        ldy _am_fine
        bne :+
        asl a
        asl a
:       clc
        adc _am_vy
        sta _am_vy
        bcc next
        inc _am_vy+1
next:   dec cnt
        beq :+
        jmp step
:       lda #0
        tax
        rts
hit:    lda nx+1
        sta _am_x
        lda nx+2
        sta _am_x+1
        lda #1
        ldx #0
        rts
.endproc

; void aim_tick(void)
.proc _aim_tick
        lda _in_keys
        and #KEY_1
        beq @key
        ldx held
        bne @key
        sta held
        lda _opt_aim
        eor #1
        sta _opt_aim
        beq @off
        lda #<s_on
        ldx #>s_on
        bne @say
@off:   lda #<s_off
        ldx #>s_off
@say:   jsr _hud_message
        jmp @aims
@key:   sta held
@aims:  lda _opt_aim
        beq @none
        lda _fl_ground
        ora _pl_dead
        bne @none
        lda _ar_centre          ; anything to aim?
        cmp #NONE
        bne :+
        lda _ar_wings
        bne :+
        lda _fd+D_GUN
        cmp #GUN_BK37
        bne @none
        lda _ar_rounds
        ora _ar_rounds+1
        beq @none
:       lda state
        beq drop
        jsr _aim_step
        cmp #0
        beq @falls
        lda _am_x
        sec
        sbc from_x
        sta _aim_away
        lda _am_x+1
        sbc from_x+1
        sta _aim_away+1
        lda #1
        sta _aim_shown
        bne @again
@falls: dec left
        bne @out
@none:  lda #0
        sta _aim_shown
@again: lda #0
        sta state
@out:   rts
.endproc

; the next bomb, or a shell of the cannon
.proc drop
        ldx #0
        stx _am_xf
        stx _am_yf
        stx _am_fine
        stx _m_a+1
        inx
        stx state
        lda _fl_x
        sta _am_x
        sta from_x
        lda _fl_x+1
        sta _am_x+1
        sta from_x+1
        lda _fl_y
        clc
        adc #4
        sta _am_y
        lda _fl_y+1
        adc #0
        sta _am_y+1
        jsr angle
        lda #48                 ; the push off the belly
        ldx _ar_centre
        cpx #NONE
        bne @bomb
        lda #24
        ldx _ar_wings
        beq @shell
@bomb:  sta _m_a
        jsr belly
        ldx #2
@speed: lda _fl_vx+0,x
        clc
        adc push_x,x
        sta _am_vx,x
        lda _fl_vx+1,x
        adc push_x+1,x
        sta _am_vx+1,x
        dex
        dex
        bpl @speed
        lda #22
        ldx #40
        bne @set
@shell: lda _fd+D_GUN           ; in quarters of a tick
        asl a
        tax
        lda _gun_speed,x
        sta _m_a
        lda _gun_speed+1,x
        sta _m_a+1
        jsr _m_cos
        clc
        adc _fl_vx
        tay
        txa
        adc _fl_vx+1
        ldx #0
        jsr @quarter
        jsr _m_sin
        sta d
        stx d+1
        lda _fl_vy
        sec
        sbc d
        tay
        lda _fl_vy+1
        sbc d+1
        ldx #2
        jsr @quarter
        ldx _fd+D_GUN
        lda _gun_life,x
        lsr a
        lsr a
        tax
        lda #1
@set:   sta _am_g
        stx left
        rts
@quarter:                       ; am_vx or am_vy = A:Y / 4
        pha
        tya
        sta _am_vx,x
        pla
        cmp #$80
        ror a
        ror _am_vx,x
        cmp #$80
        ror a
        ror _am_vx,x
        sta _am_vx+1,x
        rts
.endproc
        .assert _fl_vy = _fl_vx+2, lderror, "in this order"
        .assert _am_vy = _am_vx+2, error, "in this order"

; void aim_draw(void)
.proc _aim_draw
        lda _aim_shown
        beq @out
        lda #1
        sta _ov_role
        lda _fl_x
        clc
        adc _aim_away
        pha
        lda _fl_x+1
        adc _aim_away+1
        tax
        pla
        sec
        sbc #5
        sta _g_x
        txa
        sbc #0
        sta _g_x+1
        ldx _g_x+1
        lda _g_x
        clc
        adc #5
        bcc :+
        inx
:       jsr _ground_y
        sec
        sbc #3
        bcs :+
        dex
:       sta _g_y
        stx _g_y+1
        jsr _ov_dot2
        lda #10
        jsr @right
        lda _g_x
        sec
        sbc #5
        sta _g_x
        bcs :+
        dec _g_x+1
:       lda _g_y
        sec
        sbc #6
        sta _g_y
        bcs :+
        dec _g_y+1
:       jmp _ov_dot2
@right: clc
        adc _g_x
        sta _g_x
        bcc :+
        inc _g_x+1
:       jmp _ov_dot2
@out:   rts
.endproc
