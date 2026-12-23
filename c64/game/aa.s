;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; aa.s -- guns, rifles and what their rounds do (aa64.h). Each gun acts
; every 4th tick. Reference: host/aa_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _aa_tick, _aa_draw, _rifle_fire, _enemy_shot, _plane_hit
        .export _opt_aa, _gn_n, _gn_unit, _gn_first, _gn_aim, _gn_cool
        .export _gn_burst, _gn_x, _gn_y, _gn_kind, _gn_time, _gn_crew
        .export dist, direction, travel, add_d, ahead   ; for fighters.s
        .exportzp dx, dy, ticks, gun, kind, far, err, t0, t1
        .import low
        .import _aa_range, _aa_slow, _aa_rate, _aa_burst, _aa_reload
        .import _aa_damage, _aa_radius, _aa_spread, _aa_traverse, _aa_barrel
        .import _atan32, _barrel_x, _barrel_y, _contact_x, _contact_y
        .import _pl_dead, _pl_dive, _fl_x, _fl_y, _fl_vx, _fl_vy, _fl_speed
        .import _opt_flags, _fl_ground, _g_tick, _un_flags, _men_ready, _rng, _rng_to
        .import _mul16_8, _div_frac, umul8, divide, _proj_new, _near_dist
        .import _pr_type, _pr_kind, _pr_pen, _pr_life, _fx_light
        .import _pr_xl, _pr_xh, _pr_yl, _pr_yh, _hit_i, _hit_what
        .import _flight_heading, _player_hit, _fx_dust, _fx_puff, _fx_boom
        .import _fx_shake, _sfx, _sfx_at, _ov_dot
        .importzp _g_x, _g_y, _view_x, _ov_role, _m_a, _m_b, plo
        .importzp _nd_x, _nd_y, _pn_x, _pn_y, _pn_vx, _pn_vy, _pn_kind

N       = 8
ENEMY   = 3                     ; weapons64.h
SHELL   = 4
FUSE    = 3
PLANE   = 4
NONE    = 255
CP_NOSE = 64
SFX_HIT = 4                     ; sound64.h
SFX_AA_MG = 10
SFX_AA_GUN = 11
SFX_FLAK = 12
SFX_RIFLE = 13

.segment "ZPVARS": zeropage
dx:     .res 2                  ; to the target
dy:     .res 2                  ; (dx and dy in one piece: X = 0 or 2)
slow:   .res 1                  ; 1024 / the round's speed
ticks:  .res 1                  ; its time of flight
gun:    .res 1
kind:   .res 1
far:    .res 2
err:    .res 2
t0:     .res 1
t1:     .res 1

.segment "BSS"
_opt_aa: .res 1
_gn_n:  .res 1
_gn_unit: .res N
_gn_first: .res N
_gn_aim: .res N
_gn_cool: .res N
_gn_burst: .res N
_gn_kind: .res N
_gn_crew: .res N
_gn_x:  .res 2*N
_gn_y:  .res 2*N
_gn_time: .res N                ; the last round's time of flight
crew:   .res 1

.segment "CODE"

; dx, dy = the aircraft from pn_x, pn_y
.proc aim_at
        lda _fl_x
        sec
        sbc _pn_x
        sta dx
        lda _fl_x+1
        sbc _pn_x+1
        sta dx+1
        lda _fl_y
        sec
        sbc _pn_y
        sta dy
        lda _fl_y+1
        sbc _pn_y+1
        sta dy+1
        rts
.endproc

; Y:A = |the word at dx + X|
.segment "GAP"
.proc abs16
        ldy dx+1,x
        lda dx,x
        cpy #$80
        bcc @out
        lda #0
        sec
        sbc dx,x
        pha
        lda #0
        sbc dx+1,x
        tay
        pla
@out:   rts
.endproc
.segment "CODE"

; m_a, m_b = |dx|, |dy|, the larger in m_a; carry clear: they were swapped
.proc sides
        ldx #0
        jsr abs16
        sta _m_a
        sty _m_a+1
        ldx #2
        jsr abs16
        sta _m_b
        sty _m_b+1
        lda _m_a
        cmp _m_b
        lda _m_a+1
        sbc _m_b+1
        bcs @out
        ldx _m_a
        lda _m_b
        stx _m_b
        sta _m_a
        ldx _m_a+1
        lda _m_b+1
        stx _m_b+1
        sta _m_a+1
@out:   rts
.endproc

; m_a, X:A = the length of dx, dy: a + b / 4 + b / 8
.proc dist
        jsr sides
        lsr _m_b+1
        ror _m_b
        lsr _m_b+1
        ror _m_b
        jsr @add
        lsr _m_b+1
        ror _m_b
@add:   lda _m_a
        clc
        adc _m_b
        sta _m_a
        tay
        lda _m_a+1
        adc _m_b+1
        sta _m_a+1
        tax
        tya
        rts
.endproc

; ticks = the round's time of flight to dx, dy: distance * slow / 1024
.proc time
        jsr dist
        lda slow
        sta _m_b
        lda #0
        sta _m_b+1
        jsr _mul16_8            ; / 4, 1 to 255
        stx t0
        lsr t0
        ror a
        lsr t0
        ror a
        ldx t0
        beq :+
        lda #255
:       tax
        bne :+
        lda #1
:       sta ticks
        rts
.endproc

; X:A = X:A * ticks / 256, signed
.proc travel
        sta _m_a
        stx _m_a+1
        lda ticks
        sta _m_b
        lda #0
        sta _m_b+1
        cpx #$80
        bcs @minus
        jmp _mul16_8
@minus: sbc _m_a                ; carry is set
        sta _m_a
        lda #0
        sbc _m_a+1
        sta _m_a+1
        jsr _mul16_8
        eor #$FF
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
        rts
.endproc

; dx, dy: where the aircraft will be after `ticks`
.proc ahead
        lda _fl_vx
        ldx _fl_vx+1
        jsr travel
        ldy #0
        jsr add_d
        lda _fl_vy
        ldx _fl_vy+1
        jsr travel
        ldy #2
.endproc                        ; falls through
; dx (Y = 0) or dy (Y = 2) += X:A
.proc add_d
        clc
        adc a:dx,y
        sta a:dx,y
        txa
        adc a:dx+1,y
        sta a:dx+1,y
        rts
.endproc

; A = the direction of dx, dy: 0 right, 64 up, 128 left
.proc direction
        jsr sides
        php
        ldx _m_a                ; the smaller by the larger
        ldy _m_b
        stx _m_b
        sty _m_a
        ldx _m_a+1
        ldy _m_b+1
        stx _m_b+1
        sty _m_a+1
        jsr _div_frac           ; X:A, up to 256
        lsr a
        lsr a
        lsr a
        cpx #0
        beq :+
        lda #32
:       tay
        lda _atan32,y
        plp
        bcs :+
        eor #$FF                ; 64 - A
        adc #65
:       bit dx+1
        bpl :+
        eor #$FF                ; 128 - A
        clc
        adc #129
:       bit dy+1
        bmi :+
        eor #$FF                ; downwards
        clc
        adc #1
:       rts
.endproc

; a round of type A, damage pn_kind, that passes dx, dy after `ticks`,
; from pn_x, pn_y. Returns its index or NONE in A and X.
.proc shoot
        pha
        ldx #2
        jsr speed
        sta _pn_vy
        sty _pn_vy+1
        ldx #0
        jsr speed
        sta _pn_vx
        sty _pn_vx+1
        pla
        jsr _proj_new
        tax
        rts

speed:  stx t1                  ; Y:A = |d| * 32 / ticks * 8, with its sign
        jsr abs16
        sta _m_a
        sty _m_a+1
        ldx #5
:       asl _m_a
        rol _m_a+1
        dex
        bne :-
        lda ticks
        jsr divide
        ldx #3
:       asl _m_a
        rol _m_a+1
        dex
        bne :-
        ldx t1
        lda dx+1,x
        bmi @minus
        lda _m_a
        ldy _m_a+1
        rts
@minus: lda #0
        sec
        sbc _m_a
        pha
        lda #0
        sbc _m_a+1
        tay
        pla
        rts
.endproc

; void rifle_fire(void)
.proc _rifle_fire
        lda _opt_aa
        beq @out
        lda _fl_ground
        bne @out
        ldx #1
:       lda _g_x,x
        sta _pn_x,x
        lda _g_y,x
        sta _pn_y,x
        dex
        bpl :-
        jsr aim_at
        lda #122
        sta slow
        jsr dist
        stx t0
        lsr t0
        ror a
        lsr t0
        ror a
        lsr t0
        ror a
        clc
        adc #10
        clc
        adc _fl_speed+1
        sta err
        jsr time                ; badly
        jsr ahead
        ldx #0
        jsr @miss
        ldx #2
        jsr @miss
        lda #1
        sta _pn_kind
        lda #ENEMY
        jsr shoot
        bmi :+                  ; none left
        lda ticks
        clc
        adc #5
        sta _pr_life,x
:       lda #SFX_RIFLE
        jmp _sfx_at
@out:   rts
@miss:  stx t1                  ; += 0 to 2 * err - 1, less err
        lda err
        asl a
        jsr _rng_to
        ldx t1
        clc
        adc dx,x
        sta dx,x
        bcc :+
        inc dx+1,x
:       lda dx,x
        sec
        sbc err
        sta dx,x
        bcs :+
        dec dx+1,x
:       rts
.endproc

; void aa_tick(void)
.proc _aa_tick
        lda _pl_dead
        ora _fl_ground
        bne @out
        lda _opt_aa
        beq @out
        lda _g_tick
        and #3
        sta gun
@loop:  ldx gun
        cpx _gn_n
        bcs @out
        jsr work
        lda gun
        clc
        adc #4
        sta gun
        bne @loop
@out:   rts
.endproc

; gun X
.proc work
        lda _gn_cool,x
        beq :+
        dec _gn_cool,x
:       ldy _gn_unit,x
        lda _un_flags,y
        bmi alive
out:    rts
alive:  lda _gn_kind,x
        sta kind
        txa
        asl a
        tay
        lda _gn_x,y
        sta _pn_x
        lda _gn_x+1,y
        sta _pn_x+1
        lda _gn_y,y
        sta _pn_y
        lda _gn_y+1,y
        sta _pn_y+1
        jsr aim_at
        lda dy                  ; at least 6 px above
        cmp #<(65536-5)
        lda dy+1
        sbc #>(65536-5)
        bvc :+
        eor #$80
:       bpl out
        jsr dist
        sta far
        stx far+1
        lda kind
        asl a
        tay
        lda _aa_range,y
        cmp far
        lda _aa_range+1,y
        sbc far+1
        bcc out
        lda gun
        jsr _men_ready
        tax
        beq out                 ; nobody at the gun
        stx crew
        ldx kind
        lda _aa_slow,x
        sta slow
        ldx gun                 ; the time changes little from tick to tick
        lda _gn_time,x
        sta ticks
        jsr ahead
        jsr time
        ldx gun
        sta _gn_time,x
        ldx kind
        bne :+
        lda ticks               ; bullets drop
        tay
        jsr umul8
        sta _m_a+1
        lda plo
        sta _m_a
        lda #47
        jsr divide
        lda dy
        sec
        sbc _m_a
        sta dy
        lda dy+1
        sbc _m_a+1
        sta dy+1
:       lda dy+1
        jpl out
        ldx #0                  ; not below 7 degrees
        jsr abs16
        sty t0
        ldx #3
:       lsr t0
        ror a
        dex
        bne :-
        sta err                 ; |dx| / 8
        clc
        adc dy
        tay
        lda t0
        adc dy+1
        bmi @high
        tya                     ; dy = -err unless it is above
        beq @high
        lda #0
        sec
        sbc err
        sta dy
        lda #0
        sbc t0
        sta dy+1
@high:
        jsr direction           ; where the barrel should point
        ; turn it
        ldx gun
        ldy kind
        sec
        sbc _gn_aim,x
        bmi @right
        sta t0
        cmp _aa_traverse,y
        bcc :+
        lda _aa_traverse,y
:       clc
        adc _gn_aim,x
        jmp @turned
@right: eor #$FF
        clc
        adc #1
        sta t0
        cmp _aa_traverse,y
        bcc :+
        lda _aa_traverse,y
:       sta t1
        lda _gn_aim,x
        sec
        sbc t1
@turned: sta _gn_aim,x
        lda _gn_cool,x
        bne none
        lda _aa_traverse,y
        clc
        adc #3
        cmp t0
        bcs fire
none:   rts

        ; how badly it is aimed
fire:   lda far
        sta _m_a
        lda far+1
        sta _m_a+1
        lda #40
        jsr divide
        ldy kind
        lda _m_a
        clc
        adc _aa_spread,y
        sta err
        lda #0
        adc #0
        sta err+1
        lda _fl_speed           ; / 400
        sta _m_a
        lda _fl_speed+1
        ldx #4
:       lsr a
        ror _m_a
        dex
        bne :-
        sta _m_a+1
        lda #25
        jsr divide
        jsr more
        lda _pl_dive            ; a small target, fast changing
        bmi :+
        sec
        sbc #31
        bcc :+
        adc #0
        ldx kind
        ldy _aa_spread,x
        jsr umul8
        sta _m_a+1
        lda plo
        sta _m_a
        lda #12
        jsr divide
        jsr more
:       ldx gun
        lda crew
        cmp _gn_crew,x
        bcs :+
        lda err+1               ; half as much again
        lsr a
        lda err
        ror a
        sta _m_a
        jsr more
:       lda _opt_flags
        lsr a                   ; OPT_EASY: again
        bcc :+
        lda err+1
        lsr a
        lda err
        ror a
        sta _m_a
        jsr more
:       lda err
        ldx err+1
        beq :+
        lda #255
:       jsr _rng_to
        sta err
        jsr _rng                ; across the line of sight
        sta t0
        jsr sides
        ldx #0
        bcc :+
        ldx #2
:       lda _m_a                ; as steep as wide: the C code moves dx
        cmp _m_b
        bne :+
        lda _m_a+1
        cmp _m_b+1
        bne :+
        ldx #0
:       lsr t0
        bcs @plus
        lda dx,x
        sec
        sbc err
        sta dx,x
        bcs @aimed
        dec dx+1,x
        jmp @aimed
@plus:  lda dx,x
        clc
        adc err
        sta dx,x
        bcc @aimed
        inc dx+1,x
@aimed:
        ldx gun                 ; from the end of the barrel
        lda _gn_aim,x
        lsr a
        lsr a
        lsr a
        tay
        lda _barrel_x,y
        ldx #0
        jsr push
        lda _barrel_y,y
        ldx #_pn_y-_pn_x
        jsr push
        ldx kind
        lda _aa_damage,x
        sta _pn_kind
        lda _pn_x
        sta _g_x
        lda _pn_x+1
        sta _g_x+1
        lda kind
        beq machine
        cmp #1
        bne flak
        lda #6                  ; the light shell bursts behind the target
        jsr _rng_to
        clc
        adc #3
        adc ticks
        jmp fused
flak:   lda far                 ; the heavy one near it
        asl a
        lda far+1
        rol a
        sta err                 ; far / 128
        asl a
        adc #3
        jsr _rng_to
        clc
        adc ticks
        clc
        sbc err                 ; + rnd - (far / 128 + 1)
fused:  pha
        lda #SHELL
        jsr shoot
        pla
        cpx #NONE
        beq :+
        sta _pr_life,x
        ldy kind
        lda _aa_radius,y
        sta _pr_pen,x
:       lda #SFX_AA_GUN
        bne sound
machine: lda #ENEMY
        jsr shoot
        bmi :+
        lda #19
        sta _pr_life,x
:       lda #SFX_AA_MG
sound:  jsr _sfx_at

        ldx gun
        ldy kind
        lda _aa_rate,y
        dec _gn_burst,x
        bne :+
        lda _aa_burst,y
        sta _gn_burst,x
        lda _aa_rate,y
        clc
        adc _aa_reload,y
:       sta _gn_cool,x
        lda crew
        cmp _gn_crew,x
        bcs :+
        lda _aa_rate,y
        lsr a
        sec
        adc _gn_cool,x
        sta _gn_cool,x
:       rts

more:   lda _m_a                ; err += its low byte
        clc
        adc err
        sta err
        bcc :+
        inc err+1
:       rts

; pn_x or pn_y (X) += the signed A. Keeps Y
push:   pha
        clc
        adc _pn_x,x
        sta _pn_x,x
        pla
        bmi :+
        bcc @rts
        inc _pn_x+1,x
@rts:   rts
:       bcs @rts
        dec _pn_x+1,x
        rts
.endproc

; void aa_draw(void)
.proc _aa_draw
        jsr low
        bcc out
        lda #1                  ; OV_DARK
        sta _ov_role
        ldx #0
loop:   cpx _gn_n
        bcs out
        txa
        asl a
        tay
        lda _gn_x,y             ; in the view?
        sta _g_x
        sec
        sbc _view_x
        sta t0
        lda _gn_x+1,y
        sta _g_x+1
        sbc _view_x+1
        beq :+
        cmp #1
        bne next
        lda t0
        cmp #<304               ; VIEW_W
        bcs next
:       lda _gn_y,y
        sta _g_y
        lda _gn_y+1,y
        sta _g_y+1
        ldy _gn_unit,x
        lda _un_flags,y
        bpl next
        stx gun
        ldy _gn_kind,x
        lda _aa_barrel,y
        sta t1
        lda _gn_aim,x
        lsr a
        lsr a
        lsr a
        sta t0
dot:    ldy t0
        lda _barrel_x,y
        ldx #0
        jsr quarter
        lda _barrel_y,y
        ldx #_g_y-_g_x
        jsr quarter
        jsr _ov_dot
        dec t1
        bne dot
        ldx gun
next:   inx
        bne loop
out:    rts

quarter: cmp #$80               ; g_x or g_y += A / 4
        ror a
        cmp #$80
        ror a
        clc
        pha
        adc _g_x,x
        sta _g_x,x
        pla
        bmi :+
        bcc @rts
        inc _g_x+1,x
@rts:   rts
:       bcs @rts
        dec _g_x+1,x
        rts
.endproc

; u8 __fastcall__ plane_hit(u8 i): the C64's aircraft is small: 24 x 10 px
; along its own axes
.proc _plane_hit
        tax
        lda _pr_xl,x
        sec
        sbc _fl_x
        sta dx
        lda _pr_yl,x
        sec
        sbc _fl_y
        sta dy
        jsr _flight_heading
        clc
        adc #CP_NOSE
        tax
        lda _contact_x,x
        sta far
        lda _contact_y,x
        sta far+1
        lda dx                  ; along it: at most 12 px
        ldy far
        jsr smul
        sta err
        stx err+1
        lda dy
        ldy far+1
        jsr smul
        clc
        adc err
        tay
        txa
        adc err+1
        ldx #120
        jsr inside
        bcs @miss
        lda dy                  ; across: 5 px
        ldy far
        jsr smul
        sta err
        stx err+1
        lda dx
        ldy far+1
        jsr smul
        sec
        sbc err
        tay
        txa
        sbc err+1
        ldx #50
        jsr inside
        bcs @miss
        lda #1
        ldx #0
        rts
@miss:  lda #0
        tax
        rts

; carry clear: A:Y is within -X..X
inside: stx t0
        cmp #$80
        bcc @plus
        eor #$FF                ; -v
        tax
        tya
        eor #$FF
        clc
        adc #1
        tay
        txa
        adc #0
@plus:  cmp #0
        bne @no                 ; 256 or more
        dey                     ; v - 1 < X; 0 wraps to 255
        cpy #255
        beq @yes
        cpy t0
        rts
@yes:   clc
        rts
@no:    sec
        rts

; X:A = A * Y, both signed
smul:   sty t1
        eor t1
        php
        eor t1
        bpl :+
        eor #$FF
        clc
        adc #1
:       sta t0
        tya
        bpl :+
        eor #$FF
        clc
        adc #1
:       ldy t0
        jsr umul8
        tax
        lda plo
        plp
        bpl @out
        eor #$FF
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
@out:   rts
.endproc

; void __fastcall__ enemy_shot(u8 k)
.proc _enemy_shot
        tay
        ldx _hit_i,y
        lda _hit_what,y
        sta kind
        lda _pr_xl,x
        sta _g_x
        lda _pr_xh,x
        sta _g_x+1
        lda _pr_yl,x
        sta _g_y
        lda _pr_yh,x
        sta _g_y+1
        lda _pr_kind,x
        sta crew                ; the damage
        lda _pr_type,x
        cmp #SHELL
        bne @bullet
        lda kind
        cmp #FUSE
        bcs @burst
@bullet: jsr _fx_dust
        lda kind
        cmp #PLANE
        bne @out
        lda crew                ; 0: a tracer of a fighter for another one
        beq @out
        lda #SFX_HIT
        jsr _sfx
        lda crew
        jmp _player_hit
@out:   rts

@burst: lda _pr_pen,x
        pha
        cmp #16
        lda #23
        bcc @puff
        lda #0
        jsr _fx_boom
        lda #SFX_FLAK
        jsr _sfx_at
        lda #31
        jsr _fx_puff
        lda _g_x                ; and one beside it
        sec
        sbc #8
        sta _g_x
        bcs :+
        dec _g_x+1
:       lda #23
        jsr _fx_puff
        lda _g_x
        clc
        adc #8
        sta _g_x
        bcc @felt
        inc _g_x+1
        bcs @felt
@puff:  jsr _fx_puff
@felt:  pla
        clc
        adc #10                 ; its reach (the PC: + 8)
        sta slow
        lda _pl_dead
        bne @out
        lda #0
        ldx kind
        cpx #PLANE
        beq @near
        lda _g_x
        sec
        sbc _fl_x
        sta _nd_x
        lda _g_x+1
        sbc _fl_x+1
        sta _nd_x+1
        lda _g_y
        sec
        sbc _fl_y
        sta _nd_y
        lda _g_y+1
        sbc _fl_y+1
        sta _nd_y+1
        jsr _near_dist
        cmp slow
        bcs @out
@near:  sta t1                  ; fragments: more and harder, the closer
        lda slow
        sec
        sbc t1
        sta t1                  ; d = reach - distance
        ldy crew
        jsr umul8
        sta _m_a+1
        lda plo
        sta _m_a
        lda slow
        jsr divide              ; damage * d / reach
        ldx #1                  ; n = 1 + 3 * d / reach
        lda t1
        asl a
        adc t1
:       sec
        sbc slow
        bcc :+
        inx
        bne :-
:       stx gun
        txa
        jsr divide              ; / n
        lda _m_a
        bne :+
        lda #1
:       sta crew
@hit:   lda crew
        jsr _player_hit
        dec gun
        bne @hit
        lda #3
        sta _fx_light           ; red
        jsr _fx_shake
        lda #SFX_HIT
        jmp _sfx
.endproc
