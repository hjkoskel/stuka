;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; The AI follows the PC's src/fighters.c, and that the AIM_* modes of
; do_ai() in Triplane Classic, Copyright (C) 1996,1997,2009 Dodekaedron
; Software Creations Oy, also licensed under the GNU GPL version 3 or later.
;
; fighters.s -- fighters and the rear gunner (fighters.h).
; Reference: host/fighters_host.c. The zero page is that of aa.s, whose
; guns have had their turn; `fi` is the fighter at work, and X mostly, too.

        .setcpu "6502"
        .macpack longbranch
        .export _fighters_start, _fighters_tick, _fighters_draw
        .export _fighters_hits, _fighters_wave
        .export _fi_n, _fi_st, _fi_type, _fi_flags, _fi_xf, _fi_xl, _fi_xh
        .export _fi_yf, _fi_yl, _fi_yh, _fi_vxl, _fi_vxh, _fi_vyl, _fi_vyh
        .export _fi_sl, _fi_sh, _fi_ang, _fi_want, _fi_thr, _fi_hp, _fi_ammo
        .export _fi_t, _fi_tgt, _fi_dist, _fi_near, _fi_unit, _fi_bombs
        .export _fi_kills, _rg_ammo, _fx_slots
        .import dist, direction, travel, add_d, ahead, umul8
        .importzp dx, dy, ticks, gun, kind, far, err, t0, t1, plo
        .importzp _m_a, _m_b, _m_ang, _g_x, _g_y, _view_x, _view_y
        .importzp _pn_x, _pn_y, _pn_vx, _pn_vy, _pn_kind, _nd_r, ptr3, ptr4
        .import _mul16_8, _m_cos, _m_sin, _rng, _rng_to, _ground_y, _ground_type
        .import _world_w, _band_y, _g_tick, _g_busy, _opt_aa, _opt_flags, _ms_alarm
        .import _fl_x, _fl_y, _fl_vx, _fl_vy, _fl_ang, _fl_speed, _fl_ud
        .import _fl_ground, _flight_alt, _pl_dead, _pl_gunner, _pl_score, _fd
        .import _proj_new, _pr_type, _pr_kind, _pr_pen, _pr_life
        .import _pr_xl, _pr_xh, _pr_yl, _pr_yh
        .import _un_n, _un_flags, _un_xl, _un_xh, _un_yl, _un_yh, _un_w
        .import _un_cl, _un_ch, _un_cols, _unit_hit
        .import _fx_dust, _fx_boom, _fx_fire, _fx_puff, _sfx_at, _hud_message
        .import _player_hit, _rules_lost, _pend, _spr_fx, _view_dark

MISSION = $A000                 ; mission64.h
MAP     = MISSION+22
FTYPE_AT = MISSION+105
ESCORT  = MISSION+107
BARE    = MISSION+108
FSET    = MISSION+110           ; bit 7: 16 headings
FPARKED = MISSION+111

N       = 6                     ; fighters.h
FREE    = 0
TAKEOFF = 1
CLIMB   = 2
CHASE   = 3
EXTEND  = 4
LEAVE   = 5
FALLING = 6
IN_FORMATION = 7
STRIKE  = 8

F_STALL  = $01
F_COMMIT = $02
F_CLIMB  = $04
F_LEFT   = $08
F_GROUND = $40
F_GERMAN = $80

FT_HP     = 1
FT_POINTS = 2
FT_TACTIC = 3
FT_SHOTS  = 4
FT_DAMAGE = 5
FT_VSTALL = 6
FT_BOMBS  = 8
FT_GERMAN = 9
FT_DOWN   = 10
FT_LOST   = 12
FT_FULL   = 16
FT_DRAG   = 58
FT_RATE   = 100
FT_SIZE   = 142
TOP_SPEED = 42*128-1

BURST   = 6
NONE    = 255
BULLET  = 1                     ; weapons64.h
BOMB    = 2
ENEMY   = 3
UF_SOVIET = $02                 ; units64.h
UF_LEFT = $04
UF_ALIVE = $80
WATER   = 3                     ; ground.h
D_REAR  = 49                    ; PlaneData (tables.h)
P_EN    = 31                    ; view.h
P_MSB   = 32
P_BIG   = 33
P_XY    = 34
P_MC    = 50
P_COL   = 51
VIEW_H  = 160
SPR_X   = 31
SPR_Y   = 54
SFX_MG = 0                      ; sound64.h
SFX_RELEASE = 2
SFX_EXPLO_SMALL = 6
SFX_CRASH = 9

fi      = gun
other   = kind
rec     = ptr4                  ; the type's numbers
at      = ptr3

.segment "BSS"
_fi_n:  .res 1
_fi_st: .res N
_fi_type: .res N
_fi_flags: .res N
_fi_ang: .res N
_fi_want: .res N
_fi_hp: .res N
_fi_ammo: .res N
_fi_bombs: .res N
fi_burst: .res N
fi_slot: .res N
_fi_xl: .res N                  ; x and y in the same order: X + Y_
_fi_xh: .res N
_fi_xf: .res N
_fi_vxl: .res N
_fi_vxh: .res N
_fi_yl: .res N
_fi_yh: .res N
_fi_yf: .res N
_fi_vyl: .res N
_fi_vyh: .res N
Y_      = _fi_yl - _fi_xl
zeroed:                         ; fresh() clears these,
_fi_t:  .res N
_fi_near: .res N
_fi_sl: .res N
_fi_sh: .res N
fi_pass: .res N
fi_cone: .res N
fi_pause: .res N
fi_wait: .res N
fi_flash: .res N
_fi_dist: .res N                ; 0: not known, so it does not close in
nones:                          ; and sets these to NONE
_fi_thr: .res N
_fi_tgt: .res N
_fi_unit: .res N
_fi_kills: .res 1
_rg_ammo: .res 1
_fx_slots: .res 1
scramble: .res 1                ; thoughts until the next one takes off
escort: .res 1                  ; the mission's, still to come
rg_burst: .res 1
rg_pause: .res 1
edge:   .res 2                  ; world_w - 140
d8:     .res 1                  ; the distance, at most 255
rel:    .res 1                  ; angle above the Stuka's tail line, + 128
limit:  .res 1                  ; closer than this it breaks off
above:  .res 1
whose:  .res 1                  ; bit 7: not the player's hit
best:   .res 1
best_d: .res 2
count:  .res 1
step:   .res 1
to_left: .res 1

.segment "RODATA"
joining: .byte "ESCORT IS JOINING", 0
taking:  .byte "FIGHTER TAKING OFF", 0
goes:    .byte "ESCORT GOES HOME", 0
bit_:    .byte $04, $08, $10, $20, $40, $80

.segment "START"
; void fighters_start(void)
.proc _fighters_start
        ldx #N-1
        lda #FREE
:       sta _fi_st,x
        dex
        bpl :-
        sta _fi_n
        sta _fi_kills
        sta rg_pause
        lda #31
        sta scramble
        lda #8
        sta rg_burst
        lda ESCORT
        sta escort
        lda _world_w
        sec
        sbc #140
        sta edge
        lda _world_w+1
        sbc #0
        sta edge+1
        rts
.endproc

.segment "CODE"

; rec = the numbers of fighter X's type
.proc record
        lda FTYPE_AT
        sta rec
        lda FTYPE_AT+1
        clc
        adc #>MISSION
        sta rec+1
        ldy _fi_type,x
@add:   dey
        bmi @out
        lda rec
        clc
        adc #FT_SIZE
        sta rec
        bcc @add
        inc rec+1
        bne @add
@out:   rts
.endproc

; dx, dy: from fighter X to the aircraft
.proc to_player
        lda _fl_x
        sec
        sbc _fi_xl,x
        sta dx
        lda _fl_x+1
        sbc _fi_xh,x
        sta dx+1
        lda _fl_y
        sec
        sbc _fi_yl,x
        sta dy
        lda _fl_y+1
        sbc _fi_yh,x
        sta dy+1
        rts
.endproc

; dx, dy: from fighter X to fighter Y
.proc to_fighter
        lda _fi_xl,y
        sec
        sbc _fi_xl,x
        sta dx
        lda _fi_xh,y
        sbc _fi_xh,x
        sta dx+1
        lda _fi_yl,y
        sec
        sbc _fi_yl,x
        sta dy
        lda _fi_yh,y
        sbc _fi_yh,x
        sta dy+1
        rts
.endproc

; dx = X:A less fighter fi's x
.proc dx_to
        ldy fi
        sec
        sbc _fi_xl,y
        sta dx
        txa
        sbc _fi_xh,y
        sta dx+1
        rts
.endproc

; dy = X:A less its y
.proc dy_to
        ldy fi
        sec
        sbc _fi_yl,y
        sta dy
        txa
        sbc _fi_yh,y
        sta dy+1
        rts
.endproc

; carry clear: -A <= dx < A, or dy for X = 2
.proc within
        sta t0
        lda dx,x
        clc
        adc t0
        tay
        lda dx+1,x
        adc #0
        bne @no
        asl t0
        cpy t0
        rts
@no:    sec
        rts
.endproc

; A = the length of dx, dy, at most 255
.proc dist8
        jsr dist
        cpx #0
        beq :+
        lda #255
:       rts
.endproc

; X:A, but at least 140 px from the ends of the world
.proc inside
        cpx #$80
        bcs @low
        cpx #0
        bne @high
        cmp #140
        bcs @high
@low:   lda #140
        ldx #0
        rts
@high:  sta t0
        cmp edge
        txa
        sbc edge+1
        bcc @ok
        lda edge
        ldx edge+1
        rts
@ok:    lda t0
        rts
.endproc

; A = |A - the angle of fighter X|
.proc off_nose
        sec
        sbc _fi_ang,x
        bpl :+
        eor #$FF
        clc
        adc #1
:       rts
.endproc

; fighter X wants to climb by A, the way it flies; returns that angle
.proc climb_by
        jsr heading
        sta _fi_want,x
        rts
.endproc

.proc heading
        tay
        lda _fi_ang,x
        clc
        adc #64
        bmi @left
        tya
        rts
@left:  tya
        eor #$FF                ; 128 - A
        clc
        adc #129
        rts
.endproc

; fighter X changes to state A
.proc state
        sta _fi_st,x
        lda #0
        sta _fi_t,x
        rts
.endproc

; the target dx, dy: fighter fi wants to go there
.proc aim
        jsr direction
        ldx fi
        sta _fi_want,x
        rts
.endproc

; carry set if the player flies to the left
.proc player_left
        lda _fl_ang+1
        clc
        adc #64
        asl a
        rts
.endproc

; carry set if fighter Y is one to fight with
.proc fights
        lda _fi_st,y
        beq @no
        cmp #FALLING
        beq @no
        lda _fi_flags,y
        asl a
        asl a                   ; F_GROUND
        bcs @no
        sec
        rts
@no:    clc
        rts
.endproc

; far, err = the speed of fighter X
.proc own_speed
        lda _fi_vxl,x
        sta far
        lda _fi_vxh,x
        sta far+1
        lda _fi_vyl,x
        sta err
        lda _fi_vyh,x
        sta err+1
        rts
.endproc

; pn_vx, pn_vy = far, err + Y px per tick along the angle A
.proc launch
        sta _m_ang+1
        sty _m_a+1
        lda #0
        sta _m_ang
        sta _m_a
        jsr _m_cos
        clc
        adc far
        sta _pn_vx
        txa
        adc far+1
        sta _pn_vx+1
        jsr _m_sin
        sta t0
        stx t1
        lda err
        sec
        sbc t0
        sta _pn_vy
        lda err+1
        sbc t1
        sta _pn_vy+1
        rts
.endproc

; pn_x, pn_y = g_x, g_y = the place of fighter X
.proc place
        lda _fi_xl,x
        sta _pn_x
        sta _g_x
        lda _fi_xh,x
        sta _pn_x+1
        sta _g_x+1
        lda _fi_yl,x
        sta _pn_y
        sta _g_y
        lda _fi_yh,x
        sta _pn_y+1
        sta _g_y+1
        rts
.endproc

; ---- new ones
; X = a new fighter of type A, or N
.proc fresh
        ldx #0
@find:  ldy _fi_st,x
        beq @free
        inx
        cpx #N
        bne @find
        rts
@free:  sta _fi_type,x
        stx fi
        inc _fi_n
        ldy #13
@field: lda #0
        cpy #4
        bcs :+
        lda #NONE
:       sta zeroed,x
        txa
        clc
        adc #N
        tax
        dey
        bne @field
        ldx fi
        tya
        sta _fi_xf,x
        sta _fi_yf,x
        sta _fi_vxl,x
        sta _fi_vxh,x
        sta _fi_vyl,x
        sta _fi_vyh,x
        jsr record
        ldy #FT_HP
        lda (rec),y
        sta _fi_hp,x
        ldy #FT_SHOTS
        lda (rec),y
        sta _fi_ammo,x
        ldy #FT_BOMBS
        lda (rec),y
        sta _fi_bombs,x
        iny
        lda (rec),y             ; FT_GERMAN
        beq :+
        lda #F_GERMAN
:       sta _fi_flags,x
        lda #BURST
        sta fi_burst,x
        rts
.endproc

; a new one of type A in the air at x = pn_x, y = pn_y, level, at 2600;
; to_left: bit 7
.proc in_air
        jsr fresh
        lda _pn_x
        sta _fi_xl,x
        lda _pn_x+1
        sta _fi_xh,x
        lda _pn_y
        sta _fi_yl,x
        lda _pn_y+1
        sta _fi_yh,x
        lda to_left
        and #$80
        sta _fi_ang,x
        sta _fi_want,x
        lda #<2600
        sta _fi_sl,x
        lda #>2600
        sta _fi_sh,x
        ldy #FT_TACTIC
        lda (rec),y
        cmp #2
        lda #STRIKE
        bcs :+
        lda #CHASE
:       sta _fi_st,x
        rts
.endproc

; pn_x = X:A = the player's x + far, or less far if the carry is set
.proc beside
        bcs @minus
        lda _fl_x
        adc far
        tay
        lda _fl_x+1
        adc far+1
        jmp @in
@minus: lda _fl_x
        sbc far
        tay
        lda _fl_x+1
        sbc far+1
@in:    tax
        tya
        jsr inside
        sta _pn_x
        stx _pn_x+1
        rts
.endproc

; far += A
.proc further
        clc
        adc far
        sta far
        bcc :+
        inc far+1
:       rts
.endproc

; far = 420, just out of sight. A = the wave: type | number << 2: count and
; carry set if there is no room for all
.proc room
        lsr a
        lsr a
        and #7
        sta count
        ldy #<420
        sty far
        ldy #>420
        sty far+1
        ldy #0
        sty step
        clc
        adc _fi_n
        cmp #N+1
        rts
.endproc

; u8 __fastcall__ fighters_wave(u16 what)
.proc _fighters_wave
        ldy _opt_aa
        beq @done
        sta other
        stx err                 ; altitude / 2
        jsr room
        bcs @no
        lda other
        and #$20                ; from the left: they fly to the right
        eor #$20
        asl a
        asl a
        sta to_left
@next:  dec count
        bmi @done
        lda to_left
        eor #$80
        asl a                   ; the carry: from the left
        jsr beside
        jsr _ground_y
        sec
        sbc err                 ; twice
        bcs :+
        dex
        sec
:       sbc err
        bcs :+
        dex
        sec
:       sbc step                ; in a loose trail
        bcs :+
        dex
:       sta _pn_y
        stx _pn_y+1
        lda other
        and #3
        jsr in_air
        lda #50
        jsr further
        lda step
        clc
        adc #12
        sta step
        bne @next
@done:  lda #1
        ldx #0
        rts
@no:    lda #0
        tax
        rts
.endproc

; the escort comes up from behind and takes its places
.proc escort_join
        lda escort
        jsr room
        jcs @out
        lda _fl_y
        sec
        sbc #50
        sta _pn_y
        lda _fl_y+1
        sbc #0
        sta _pn_y+1
        jsr player_left
        ror to_left
@next:  lda _pn_y+1             ; not above 60
        bmi @high
        bne :+
        lda _pn_y
        cmp #60
        bcs :+
@high:  lda #60
        sta _pn_y
        lda #0
        sta _pn_y+1
:       lda to_left
        eor #$80
        asl a
        jsr beside
        lda escort
        and #3
        jsr in_air
        lda #IN_FORMATION
        sta _fi_st,x
        lda step
        sta fi_slot,x
        inc step
        lda #<3200
        sta _fi_sl,x
        lda #>3200
        sta _fi_sh,x
        bit to_left
        bpl :+
        lda _fi_flags,x
        ora #F_LEFT
        sta _fi_flags,x
:       lda #40
        jsr further
        lda _pn_y
        sec
        sbc #14
        sta _pn_y
        bcs :+
        dec _pn_y+1
:       dec count
        bne @next
        lda #0
        sta escort
        lda #<joining
        ldx #>joining
        jmp _hud_message
@out:   rts
.endproc

; after the alarm the parked fighters take off, one at a time
.proc scramble_tick
        lda _ms_alarm
        beq @out
        dec scramble
        bne @out
        lda #50
        sta scramble
        lda _fi_n
        cmp #N
        beq @out
        lda BARE
        sta at
        lda BARE+1
        clc
        adc #>MISSION
        sta at+1
@unit:  ldy #0
        lda (at),y
        cmp #NONE
        beq @out
        sta other
        tax
        lda _un_flags,x
        bpl @skip
        inc _g_busy
        and #UF_LEFT
        sta to_left
        lda _un_w,x
        lsr a
        clc
        adc _un_xl,x
        sta _pn_x
        lda _un_xh,x
        adc #0
        sta _pn_x+1
        jsr runway
        bcc @go                 ; else it stays where it is
@skip:  ldx other
        lda _un_cols,x
        sec
        adc at
        sta at
        bcc @unit
        inc at+1
        bne @unit
@out:   rts

@go:    lda FPARKED
        jsr fresh
        lda _pn_x
        sta _fi_xl,x
        lda _pn_x+1
        sta _fi_xh,x
        tax
        lda _pn_x
        jsr _ground_y
        sec
        sbc #4                  ; GEAR_H
        bcs :+
        dex
:       ldy fi
        sta _fi_yl,y
        txa
        ldx fi
        sta _fi_yh,x
        lda to_left             ; $04
        beq :+
        lda #128
:       sta _fi_ang,x
        sta _fi_want,x
        lda #F_GROUND
        sta _fi_flags,x
        lda #TAKEOFF
        sta _fi_st,x
        ldy other
        tya
        sta _fi_unit,x
        lda _un_flags,y         ; it is no unit any more, but not lost
        and #<~UF_ALIVE
        sta _un_flags,y
        lda _un_cl,y            ; the ground without it
        clc
        adc MAP
        sta rec
        lda _un_ch,y
        adc MAP+1
        adc #>MISSION
        sta rec+1
        lda _un_cols,y
        tax
        ldy #1
@col:   lda (at),y
        dey
        sta (rec),y
        iny
        iny
        dex
        bne @col
        lda #<taking
        ldx #>taking
        jmp _hud_message
.endproc

; carry clear if a fighter can take off from pn_x
.proc runway
        lda _pn_x
        and #$F8
        sta far
        lda _pn_x+1
        sta far+1
        lda #28
        sta count
        lda far
        ldx far+1
        jsr _ground_y
        sta step
@next:  lda far                 ; within the world?
        cmp #8
        lda far+1
        sbc #0
        bcc @no
        lda _world_w
        sec
        sbc #8
        sta t0
        lda _world_w+1
        sbc #0
        sta t1
        lda far
        cmp t0
        lda far+1
        sbc t1
        bcs @no
        lda far
        ldx far+1
        jsr _ground_y
        clc
        adc #2
        sec
        sbc step
        cmp #5
        bcs @no
        lda far
        ldx far+1
        jsr _ground_type
        cmp #WATER
        beq @no
        lda to_left
        bne @left
        lda #8
        jsr further
        jmp @on
@left:  lda far
        sec
        sbc #8
        sta far
        bcs @on
        dec far+1
@on:    dec count
        bne @next
        clc
        rts
@no:    sec
        rts
.endproc

; ---- damage
; fighter X is hit by A; whose: bit 7: not the player's. Keeps X; rec
; becomes its own
.proc hurt
        stx victim
        pha
        lda #2
        sta fi_flash,x
        jsr record
        jsr place
        jsr _fx_dust
        ldx victim
        pla
        sta t0
        lda _fi_hp,x
        sec
        sbc t0
        beq @down
        bcc @down
        sta _fi_hp,x
        rts
@down:  lda #0
        sta _fi_hp,x
        sta _fi_near,x
        sta _fi_thr,x
        lda #FALLING
        jsr state
        lda _fi_flags,x
        and #<~F_GROUND
        sta _fi_flags,x
        ldy #FT_LOST
        ora whose
        bmi @say
        inc _fi_kills
        ldy #FT_POINTS
        lda (rec),y
        clc
        adc _pl_score
        sta _pl_score
        bcc :+
        inc _pl_score+1
:       ldy #FT_DOWN
@say:   iny
        lda (rec),y
        clc
        adc #>MISSION
        tax
        dey
        lda (rec),y
        jsr _hud_message
        ldx victim
        lda _fi_unit,x
        cmp #NONE
        beq :+
        jsr _rules_lost         ; a target of the mission
        ldx victim
        lda #NONE
        sta _fi_unit,x
:       lda #0
        jsr _fx_boom
        lda #SFX_EXPLO_SMALL
        jsr _sfx_at
        ldx victim
        rts
.endproc
.segment "BSS"
victim: .res 1
.segment "CODE"

; fighter X = fi hits the ground
.proc crash
        lda _fi_st,x
        cmp #FALLING
        beq :+
        lda #0                  ; flown into it: that counts, too
        sta whose
        lda #255
        jsr hurt
:       jsr place
        lda #0
        jsr _fx_boom
        lda #60
        jsr _fx_fire
        lda #SFX_CRASH
        jsr _sfx_at
        ldx fi
.endproc                        ; falls through
.proc gone
        lda #FREE
        sta _fi_st,x
        sta _fi_near,x
        dec _fi_n
        rts
.endproc

; void fighters_hits(void): the player's rounds
.proc _fighters_hits
        lda _fi_n
        beq @out
        ldx #N-1
@next:  lda _fi_near,x
        bne @near
@no:    dex
        bpl @next
@out:   rts
@near:  lda _fi_xl,x            ; the box's corner
        sec
        sbc #11
        sta far
        lda _fi_xh,x
        sbc #0
        sta far+1
        lda _fi_yl,x
        sec
        sbc #4                  ; the PC: 25 x 8 px along its axes
        sta err
        lda _fi_yh,x
        sbc #0
        sta err+1
        ldy #13
@round: lda _pr_type,y
        cmp #BULLET
        bne @miss
        lda _pr_xl,y
        sec
        sbc far
        sta t0
        lda _pr_xh,y
        sbc far+1
        bne @miss
        lda t0
        cmp #22
        bcs @miss
        lda _pr_yl,y
        sec
        sbc err
        sta t0
        lda _pr_yh,y
        sbc err+1
        bne @miss
        lda t0
        cmp #8
        bcs @miss
        lda #0
        sta whose
        sta _pr_type,y
        sty count
        lda _pr_kind,y
        jsr hurt
        ldy count
        lda _fi_near,x
        beq @no
@miss:  dey
        bpl @round
        bmi @no
.endproc

; ---- flying
; fighter X = fi turns and accelerates
.proc physics
        jsr record
        lda _fi_sl,x
        asl a
        lda _fi_sh,x
        rol a
        sta step                ; the tables' index: speed / 128
        ldy #FT_VSTALL
        lda (rec),y
        sta far
        iny
        lda (rec),y
        sta far+1
        lda #0
        sta t1
        lda _fi_flags,x
        and #F_GROUND
        beq @air

        lda step                ; it rolls. The step is positive
        clc
        adc #FT_FULL
        tay
        lda (rec),y
        asl a
        sec
        sbc #4
        sta t0
        jsr faster
        lda #140
        jsr further
        lda _fi_sl,x
        cmp far
        lda _fi_sh,x
        sbc far+1
        jcc @speed
        lda _fi_flags,x
        and #<~F_GROUND
        sta _fi_flags,x
        lda #5
        jsr heading
        sta _fi_ang,x
        jmp @speed

@air:   lda step
        clc
        adc #FT_RATE
        tay
        lda (rec),y
        sta count               ; what it can turn now
        lda _fi_yh,x            ; stalled? Too high: the engine gets no air
        bmi @stall
        bne :+
        lda _fi_yl,x
        cmp #12
        bcc @stall
:       lda _fi_sl,x
        cmp far
        lda _fi_sh,x
        sbc far+1
        bcs @flies
@stall: lda _fi_flags,x
        ora #F_STALL
        bne @set
@flies: ldy far+1
        iny
        tya
        cmp _fi_sh,x
        bcs @same
        lda _fi_flags,x
        and #<~F_STALL
@set:   sta _fi_flags,x
@same:  lda _fi_flags,x
        lsr a
        lda _fi_want,x
        bcc :+
        lda #5
        sta count
        lda #<-25
        jsr heading
:       sta other
        jsr off_nose
        sta t0
        lda count
        lsr a
        lsr a
        cmp t0
        lda #0
        bcs @turned             ; near enough
        lda t0
        cmp count
        bcc :+
        lda count
:       tay                     ; how far
        lda other
        sec
        sbc _fi_ang,x
        php
        tya
        plp
        bpl :+
        eor #$FF
        clc
        adc #1
:       clc
        adc _fi_ang,x
        sta _fi_ang,x
        tya
@turned: sta err                ; what it turned

        lda step
        clc
        adc #FT_DRAG
        tay
        lda (rec),y
        sta t0
        lda step
        clc
        adc #FT_FULL
        tay
        lda (rec),y
        ldy _fi_thr,x
        cpy #255
        beq @a
        sec
        sbc t0                  ; between idling and full throttle
        jsr umul8
        clc
        adc t0
@a:     ldx fi
        asl a                   ; * 2, with its sign
        sta t0
        lda #0
        sbc #0
        eor #$FF
        sta t1
        jsr faster
        lda _fi_ang,x           ; gravity: 144 * sin
        sta _m_ang+1
        lda #0
        sta _m_ang
        sta _m_a+1
        lda #144
        sta _m_a
        jsr _m_sin
        jsr slower
        lda _fi_sh,x            ; turning costs speed
        ldy err
        jsr umul8
        lda plo
        lsr a
        ldx #0
        jsr slower
        lda _fi_sh,x            ; 256 to TOP_SPEED
        bmi @least
        beq @least
        cmp #>(TOP_SPEED+1)
        bcc @speed
        lda #<TOP_SPEED
        ldy #>TOP_SPEED
        bne @limit
@least: lda #0
        ldy #1
@limit: sta _fi_sl,x
        tya
        sta _fi_sh,x

@speed: lda _fi_sl,x            ; px per tick: * 77 / 256
        sta _m_a
        lda _fi_sh,x
        sta _m_a+1
        lda #77
        sta _m_b
        lda #0
        sta _m_b+1
        sta _m_ang
        jsr _mul16_8
        sta _m_a
        stx _m_a+1
        ldx fi
        lda _fi_ang,x
        sta _m_ang+1
        jsr _m_cos
        ldy fi
        sta _fi_vxl,y
        txa
        sta _fi_vxh,y
        lda _fi_flags,y
        and #F_GROUND
        beq :+
        lda #0
        tax
        beq @vy
:       jsr _m_sin
        eor #$FF
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
@vy:    ldy fi
        sta _fi_vyl,y
        txa
        ldx fi
        sta _fi_vyh,x

        lda _fi_vxh,x           ; it turns back 40 px from the world's ends
        bmi @west
        ora _fi_vxl,x
        beq @height
        lda _world_w
        sec
        sbc _fi_xl,x
        tay
        lda _world_w+1
        sbc _fi_xh,x
        bmi @back
        bne @height
        cpy #40
        bcs @height
        bcc @back
@west:  lda _fi_xh,x
        bmi @back
        bne @height
        lda _fi_xl,x
        cmp #40
        bcs @height
@back:  lda #128
        sec
        sbc _fi_ang,x
        sta _fi_ang,x
        sta _fi_want,x

@height: lda _fi_yh,x
        bpl :+
        lda #0
        sta _fi_yl,x
        sta _fi_yh,x
        rts
:       lda _band_y             ; far above the ground?
        sec
        sbc #4
        sta t0
        lda _band_y+1
        sbc #0
        sta t1
        lda _fi_yl,x
        cmp t0
        lda _fi_yh,x
        sbc t1
        bcc @out
        lda _fi_flags,x
        and #F_GROUND
        bne @out
        jsr ground
        ldy fi                  ; y + 3 >= the ground's
        clc
        sbc _fi_yl,y            ; ground - y - 1 < 3
        sta t0
        txa
        sbc _fi_yh,y
        bmi @hit
        bne @out
        lda t0
        cmp #3
        bcs @out
@hit:   ldx fi
        jmp crash
@out:   rts

; the speed of fighter fi += t1:t0
faster: ldx fi
        lda _fi_sl,x
        clc
        adc t0
        sta _fi_sl,x
        lda _fi_sh,x
        adc t1
        sta _fi_sh,x
        rts
; -= X:A
slower: sta t0
        stx t1
        ldx fi
        lda _fi_sl,x
        sec
        sbc t0
        sta _fi_sl,x
        lda _fi_sh,x
        sbc t1
        sta _fi_sh,x
        rts
.endproc

; X:A = the ground below fighter X
.proc ground
        ldy _fi_xl,x
        lda _fi_xh,x
        tax
        tya
        jmp _ground_y
.endproc

; ---- fighting
; a round of damage pn_kind from fighter fi at the angle A. 0: only to be
; seen
.proc shot
        pha
        lda _opt_flags
        lsr a                   ; OPT_EASY: by up to 3 instead of 2
        lda #2
        adc #0
        sta t0
        sec
        rol a
        jsr _rng_to
        sec
        sbc t0
        sta t0
        ldx fi
        jsr own_speed
        jsr place
        pla
        clc
        adc t0
        ldy #12
        jsr launch
        lda #ENEMY
        jsr _proj_new
        cmp #NONE
        beq :+
        tax
        lda #17
        sta _pr_life,x
:       lda #SFX_MG
        jmp _sfx_at
.endproc

; Z clear if fighter X can fire
.proc may_fire
        lda fi_pause,x
        bne @no
        lda _fi_ammo,x
        rts
@no:    lda #0
        rts
.endproc

.proc fired
        ldx fi
        dec _fi_ammo,x
        inc fi_pass,x
        dec fi_burst,x
        bne :+
        lda #BURST
        sta fi_burst,x
        lda #4
        sta fi_pause,x
:       rts
.endproc

; A = dx, dy's bearing from the Stuka, which it points to: the angle above
; the tail line, toward its top; + 128
.segment "HICODE2"
.proc bearing
        jsr direction           ; both turned by half a circle
        sec
        sbc _fl_ang+1
        ldy _fl_ud
        bne :+
        eor #$FF
        clc
        adc #1
:       eor #$80
        rts
.endproc
.segment "CODE"

; Z clear if the Stuka's gunner can fire
.proc gunner_ready
        lda _pl_dead
        ora _fl_ground
        bne @no
        lda _pl_gunner
        beq @out
        lda _rg_ammo
@out:   rts
@no:    lda #0
        rts
.endproc

; away from its target, then round again: diving fighters climb, turning
; ones dive away below the tail
.proc extend
        ldy #FT_TACTIC
        lda (rec),y
        tay
        lda _fi_flags,x
        and #F_CLIMB
        beq :+
        lda _fi_t,x
        cmp #5
        lda #25                 ; over the top of it
        bcc @want
:       lda #<-11
        cpy #1
        bne @want
        lda _fi_t,x
        cmp #7
        lda #<-18
        bcc @want
        lda #21
@want:  sty t0
        jsr climb_by
        ldy #8
        lda t0
        cmp #1
        bne :+
        ldy #19
:       lda _fi_flags,x
        bpl :+
        ldy #3
:       tya
        cmp _fi_t,x
        bcs :+
        lda #0
        sta _fi_dist,x
        lda #CHASE
        jmp state
:       rts
.endproc

; dx, dy: from fighter X = fi to its target, which moves with far, err
.proc chase
        ldy #0                  ; is it above the target?
        lda dy+1
        bmi :+
        ora dy
        beq :+
        ldy #F_CLIMB
:       sty above
        jsr dist8
        sta d8
        ldx fi
        lda _fi_dist,x          ; how fast it closes in
        sec
        sbc d8
        bcs :+
        lda #0
:       cmp #41
        bcc :+
        lda #40
:       asl a                   ; as on the PC: 26 px and 10 of its ticks
        adc #26
        sta limit
        lda d8
        sta _fi_dist,x
        lda #0
        sta rel
        lda _fi_tgt,x
        cmp #NONE
        bne @run                ; a dogfight: no gunner to avoid
        lda d8
        cmp #255
        beq @ready
        jsr gunner_ready
        beq @ready
        jsr bearing
        sta rel
@ready: ldx fi
        lda _fi_flags,x
        and #F_COMMIT
        bne @run
        lda rel
        cmp #128-18
        bcs @stalk
@run:   lda _fi_flags,x
        ora #F_COMMIT
        sta _fi_flags,x
        lda d8                  ; its rounds fly 12 px per tick
        lsr a
        lsr a
        clc
        adc d8
        ror a
        lsr a
        lsr a
        lsr a
        sta ticks
        ldy #0
        jsr lead
        lda fi
        clc
        adc #Y_
        tax
        ldy #2
        jsr lead
        jmp @aim
@stalk: lda #0                  ; get below and behind the tail first
        sta _m_a+1
        lda #25
        sta _m_a
        lda _fl_ang
        sta _m_ang
        lda _fl_ang+1
        sta _m_ang+1
        jsr _m_cos
        sta t0
        stx t1
        lda dx
        sec
        sbc t0
        sta dx
        lda dx+1
        sbc t1
        sta dx+1
        jsr _m_sin
        clc
        adc #75
        bcc :+
        inx
:       ldy #2
        jsr add_d
@aim:   jsr aim

        ; dist reads up to 7 % too long, most of all where fighters sit
        ; behind a tail
        ldy #150*16/15            ; fire?
        lda _fi_flags,x
        bpl :+
        ldy #180*16/15
:       cpy d8
        beq @held
        bcc @held
        lda _fi_want,x
        jsr off_nose
        cmp #6
        bcs @held
        jsr may_fire
        beq @held
        lda _fi_tgt,x
        cmp #NONE
        bne :+
        ldy #FT_DAMAGE
        lda (rec),y
        .byte $2C
:       lda #0
        sta _pn_kind
        lda _fi_ang,x
        jsr shot
        ldx fi
        ldy _fi_tgt,x
        cpy #NONE
        beq @fired
        lda d8                  ; the dice decide between fighters
        jsr _rng_to
        cmp #40
        bcs @fired
        lda #$80
        sta whose
        ldx fi
        ldy #FT_DAMAGE
        lda (rec),y
        ldy _fi_tgt,x
        pha
        tya
        tax
        pla
        jsr hurt
        ldx fi
        jsr record
@fired: jsr fired
@held:
        lda rel                 ; too long before the rear gun?
        sec
        sbc #128-7
        cmp #53+7+1
        bcs @clear
        lda d8
        cmp #170
        bcs @clear
        inc fi_cone,x
        bne :+
@clear: lda #0
        sta fi_cone,x
:
        lda d8                  ; time to break off?
        cmp limit
        bcc @break
        lda _fi_flags,x
        bmi @out                ; an escort stays on its tail
        lda fi_pass,x
        cmp #2*BURST
        bcs @break
        lda fi_cone,x
        cmp #10
        bcs @break
        ldy #FT_TACTIC
        lda (rec),y
        cmp #1
        bne @out
        lda d8
        cmp #60
        bcs @out
        lda _fi_t,x
        cmp #32
        bcc @out
@break: lda #0
        sta fi_pass,x
        sta fi_cone,x
        lda _fi_flags,x
        and #<~(F_COMMIT|F_CLIMB)
        ora above
        sta _fi_flags,x
        lda #EXTEND
        jsr state
        jmp extend              ; at once: they close fast
@out:   rts

; dx or dy (Y) += (the target's speed - its own / 4) * ticks / 256
lead:   sty t0
        lda _fi_vxl,x
        sta _m_a
        lda _fi_vxh,x
        cmp #$80
        ror a
        ror _m_a
        cmp #$80
        ror a
        ror _m_a
        sta _m_a+1
        lda a:far,y
        sec
        sbc _m_a
        pha
        lda a:far+1,y
        sbc _m_a+1
        tax
        pla
        jsr travel
        ldy t0
        jmp add_d
.endproc

; a Soviet pilot turns on an escort that is after him, or close
.proc soviet_pick
        lda #NONE
        sta best
        ldy _pl_dead
        bne :+
        ldy _fi_near,x
        beq :+
        lda #140
:       sta best_d
        ldy #N-1
@next:  lda _fi_flags,y
        bpl @no
        jsr fights
        bcc @no
        sty other
        jsr to_fighter
        jsr dist8
        ldx fi
        ldy other
        cmp best_d
        bcs @no
        cmp #110
        bcc @yes
        sta t0
        lda _fi_st,y
        cmp #CHASE
        bne @no
        lda _fi_tgt,y
        cmp fi
        bne @no
        lda t0
@yes:   sta best_d
        sty best
@no:    dey
        bpl @next
        lda best
        cmp _fi_tgt,x
        beq @out
        sta _fi_tgt,x
        lda #0
        sta _fi_dist,x
        lda _fi_flags,x
        and #<~F_COMMIT
        sta _fi_flags,x
@out:   rts
.endproc

; A = Y = the nearest Soviet fighter close to the player, rather one that
; nobody is after; NONE: there is none
.proc escort_pick
        lda #NONE
        sta best
        sta best_d
        sta best_d+1
        lda #N-1
        sta other
@next:  ldy other
        lda _fi_flags,y
        jmi @no
        jsr fights
        jcc @no
        lda _fi_st,y
        cmp #LEAVE
        beq @no
        ldx other
        jsr to_player
        jsr dist
        sta t0
        cpx #>380
        bcc :+
        bne @no
        cmp #<380
        beq :+
        bcs @no
:       lda #128                ; close to him: 120 less
        cpx #0
        bne :+
        ldx t0
        cpx #220
        bcs :+
        lda #8
:       sta step
        ldx fi
        ldy other
        jsr to_fighter
        jsr dist
        clc
        adc step
        sta _m_a
        bcc :+
        inx
:       stx _m_a+1
        ldx #N-1
@comrade: cpx fi
        beq :+
        lda _fi_flags,x
        bpl :+
        lda _fi_st,x
        cmp #CHASE
        bne :+
        lda _fi_tgt,x
        cmp other
        bne :+
        lda _m_a
        clc
        adc #150
        sta _m_a
        bcc :+
        inc _m_a+1
:       dex
        bpl @comrade
        lda _m_a
        cmp best_d
        lda _m_a+1
        sbc best_d+1
        bcs @no
        lda _m_a
        sta best_d
        lda _m_a+1
        sta best_d+1
        lda other
        sta best
@no:    dec other
        jpl @next
        ldx fi
        lda best
        rts
.endproc

; circles over far, turning A px aside from it
.proc circle
        sta t0
        lda _fi_flags,x
        and #F_LEFT
        bne @left
        lda t0
        jsr further
        jmp @x
@left:  lda far
        sec
        sbc t0
        sta far
        bcs @x
        dec far+1
@x:     lda far
        ldx far+1
        jsr inside
        sta far
        stx far+1
        jsr dx_to
        lda #40
        ldx #0
        jsr within
        bcs :+
        ldx fi
        lda _fi_flags,x
        eor #F_LEFT
        sta _fi_flags,x
:       lda far
        ldx far+1
        jsr _ground_y
        sec
        sbc #<260
        pha
        txa
        sbc #>260
        tax
        pla
        jsr dy_to
        jsr aim
        lda #200
        sta _fi_thr,x
        rts
.endproc

; above and behind the player; while he is down, circling over him
.proc formation
        lda _pl_dead
        ora _fl_ground
        beq @fly
        lda _fl_x
        sta far
        lda _fl_x+1
        sta far+1
        lda #250
        jmp circle

@fly:   ldy fi_slot,x
        lda #45
        sta far
        lda #0
        sta far+1
        lda #30                 ; and that much above him
        sta step
@slot:  dey
        bmi @place
        lda #30
        jsr further
        lda step
        clc
        adc #14
        sta step
        bne @slot
@place: jsr player_left
        php
        lda #0
        rol a
        eor #1
        lsr a                   ; the carry: to his left
        jsr beside
        jsr dx_to
        lda _pn_x
        ldx _pn_x+1
        jsr _ground_y           ; at least 160 above the ground
        sec
        sbc #160
        bcs :+
        dex
:       sta t0
        stx t1
        lda _fl_y
        sec
        sbc step
        tay
        lda _fl_y+1
        sbc #0
        tax                     ; X:Y = beside him
        cpy t0
        sbc t1
        bvc :+
        eor #$80
:       bmi :+
        ldy t0
        ldx t1
:       txa                     ; at least 40
        bmi @top
        bne :+
        cpy #40
        bcs :+
@top:   ldy #40
        ldx #0
:       tya
        jsr dy_to
        plp                     ; how far it is behind its place
        lda dx
        ldx dx+1
        bcc :+
        eor #$FF
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
:       sta far
        stx far+1

        ldx fi
        lda #255
        sta _fi_thr,x
        jsr dist
        cpx #0
        bne @aim
        cmp #201
        bcs @aim
        ldy #FT_VSTALL          ; vstall + 300
        lda (rec),y
        adc #<300               ; carry is clear
        sta t0
        iny
        lda (rec),y
        adc #>300
        sta t1
        ldx fi
        lda _fi_sl,x
        cmp t0
        lda _fi_sh,x
        sbc t1
        bcc @aim
        asl far                 ; faster behind it, slower ahead of it:
        rol far+1               ; (his speed + 6 * far - its own) / 4 + 128
        lda far
        ldy far+1
        asl far
        rol far+1
        clc
        adc far
        sta far
        tya
        adc far+1
        sta far+1
        lda _fl_speed
        clc
        adc far
        sta far
        lda _fl_speed+1
        adc far+1
        sta far+1
        lda far
        sec
        sbc _fi_sl,x
        sta far
        lda far+1
        sbc _fi_sh,x
        cmp #$80
        ror a
        ror far
        cmp #$80
        ror a
        ror far
        tay
        lda far
        clc
        adc #128
        bcc :+
        iny
:       cpy #0
        beq @in
        bmi @slow
        lda #254
        bne @thr
@in:    cmp #255
        bne :+
        lda #254
:       cmp #24
        bcs @thr
@slow:  lda #24
@thr:   sta _fi_thr,x
@aim:   lda #10
        sta ticks
        jsr ahead
        jmp aim
.endproc

; ---- the Il-2
; X = fi's target = our nearest unit ahead, or any if none is ahead
.proc strike_pick
        lda #NONE
        sta best
        sta best_d
        lda #$7F
        sta best_d+1
        lda _fi_ang,x
        clc
        adc #64
        sta to_left
        ldy #0
@next:  cpy _un_n
        bcs @done
        lda _un_flags,y
        and #UF_ALIVE|UF_SOVIET
        cmp #UF_ALIVE
        bne @no
        lda _un_xl,y
        sec
        sbc _fi_xl,x
        sta far
        lda _un_xh,y
        sbc _fi_xh,x
        sta far+1
        bit to_left
        bpl :+
        jsr negate
:       lda far+1               ; ahead: 60 or more
        bmi @behind
        bne @near
        lda far
        cmp #60
        bcs @near
@behind: jsr negate             ; 2000 - d
        lda far
        clc
        adc #<2000
        sta far
        lda far+1
        adc #>2000
        sta far+1
@near:  lda far
        cmp best_d
        lda far+1
        sbc best_d+1
        bcs @no
        lda far
        sta best_d
        lda far+1
        sta best_d+1
        sty best
@no:    iny
        bne @next
@done:  lda best
        sta _fi_tgt,x
        rts
.endproc

.proc negate                    ; far
        lda #0
        sec
        sbc far
        sta far
        lda #0
        sbc far+1
        sta far+1
        rts
.endproc

; over the ground: guns in a shallow dive, two bombs per pass
.proc strike
        ldy _fi_tgt,x
        cpy #NONE
        beq @pick
        lda _un_flags,y
        bpl @pick
        lda _fi_t,x
        and #7
        bne @have
@pick:  jsr strike_pick
        cmp #NONE
        beq @leave
@have:  lda _fi_bombs,x
        ora _fi_ammo,x
        bne @go
@leave: lda #LEAVE
        jmp state

@go:    ldy _fi_tgt,x
        sty other
        jsr target
        tax
        lda _g_x
        jsr dx_to
        lda _g_y
        ldx _g_y+1
        jsr dy_to
        ldx fi
        lda dx
        sta far
        lda dx+1
        sta far+1
        lda _fi_ang,x
        clc
        adc #64
        bpl :+
        jsr negate
:       ldy far+1               ; how far ahead
        bmi @passed
        bne @approach
        lda far
        cmp #51
        bcc @past
        cmp #220
        bcc @attack
@approach:
        lda _g_x
        ldx _g_x+1
        jsr _ground_y
        sec
        sbc #120
        bcs :+
        dex
:       jsr dy_to
        jmp aim
@passed: iny
        bne @approach
        lda far
        cmp #7                  ; -250 < d
        bcc @approach
@past:  lda #14                 ; away, and round again
        jmp climb_by

@attack: jsr direction
        ldx fi
        sta _fi_want,x
        lda #0
        jsr heading
        sec
        sbc _fi_want,x
        bpl :+
        eor #$FF
        clc
        adc #1
:       cmp #26
        bcc :+
        lda #<-25               ; no steeper
        jsr climb_by
:       lda _fi_want,x
        jsr off_nose
        cmp #5
        bcs @bombs
        jsr may_fire
        beq @bombs
        lda #1
        sta _pn_kind
        lda _fi_ang,x
        jsr shot
        jsr fired
        jsr _rng
        cmp #71                 ; the PC's 1 in 6, for 0.6 times the rounds
        bcs :+
        ldx fi                  ; its 23 mm shells
        jsr own_speed
        jsr same_speed
        lda #15
        sta _pn_kind
        lda #4
        sta _nd_r
        lda other
        jsr _unit_hit
:       ldy other
        jsr target
@bombs: ldx fi
        lda _fi_bombs,x
        beq @out
        lda fi_wait,x
        bne @out
        jsr falls_to
        lda #14
        ldx #0
        jsr within
        bcs @out
        ldx fi
        jsr place
        lda _pn_y
        clc
        adc #4
        sta _pn_y
        bcc :+
        inc _pn_y+1
:       jsr same_speed
        lda #4                  ; FAB 100
        sta _pn_kind
        lda #BOMB
        jsr _proj_new
        cmp #NONE
        beq @out
        ldx fi
        ldy #1
        dec _fi_bombs,x
        lda _fi_bombs,x
        lsr a
        bcs :+
        ldy #31
:       tya
        sta fi_wait,x
        lda #SFX_RELEASE
        jmp _sfx_at
@out:   rts

; g_x, g_y = the middle of unit Y; A = g_x+1
target: lda _un_yl,y
        clc
        adc #4
        sta _g_y
        lda _un_yh,y
        adc #0
        sta _g_y+1
        lda _un_w,y
        lsr a
        clc
        adc _un_xl,y
        sta _g_x
        lda _un_xh,y
        adc #0
        sta _g_x+1
        rts

same_speed:                     ; pn_vx, pn_vy = far, err
        ldx #1
:       lda far,x
        sta _pn_vx,x
        lda err,x
        sta _pn_vy,x
        dex
        bpl :-
        rts
.endproc

; dx = from g_x to where a bomb of fighter X would land at the height g_y;
; far, err = the fighter's speed
.proc falls_to
        jsr own_speed
        lda _fi_yl,x
        sta t0
        lda _fi_yh,x
        sta t1
        lda err
        sta _m_a
        lda err+1
        sta _m_a+1
        lda #0
        sta ticks
@fall:  lda t0
        cmp _g_y
        lda t1
        sbc _g_y+1
        bcs @down
        lda ticks
        cmp #60
        bcs @down
        adc #4
        sta ticks
        lda _m_a                ; y += v * 4 / 256
        asl a
        sta plo
        lda _m_a+1
        rol a
        asl plo
        rol a
        ldy #0
        cmp #$80
        bcc :+
        dey
        clc
:       adc t0
        sta t0
        tya
        adc t1
        sta t1
        lda _m_a
        clc
        adc #88
        sta _m_a
        bcc @fall
        inc _m_a+1
        bcs @fall
@down:  lda ticks               ; it landed during the last 4 ticks
        beq :+
        dec ticks
        dec ticks
:       lda far
        ldx far+1
        jsr travel
        ldy fi
        clc
        adc _fi_xl,y
        sta t0
        txa
        adc _fi_xh,y
        tax
        lda t0
        sec
        sbc _g_x
        sta dx
        txa
        sbc _g_x+1
        sta dx+1
        rts
.endproc

; its gunner looks back
.proc il2_gunner
        lda _pl_dead
        ora _fl_ground
        bne @out
        lda _fi_near,x
        beq @out
        jsr dist8
        cmp #171
        bcs @out
        jsr direction
        sta other
        ldx fi
        eor #$80
        jsr off_nose
        cmp #40
        bcs @out
        jsr _rng
        cmp #164
        bcs @out
        lda #2
        sta _pn_kind
        lda other
        jmp shot
@out:   rts
.endproc

; ---- thinking
.segment "RODATA"
states: .word takeoff-1, climb-1, chasing-1, extend-1, leave-1, falling-1
        .word escorting-1, strike-1
.segment "CODE"

; fighter X = fi
.proc think
        jsr record
        inc _fi_t,x
        bne :+
        dec _fi_t,x
:       lda fi_pause,x
        beq :+
        dec fi_pause,x
:       lda fi_wait,x
        beq :+
        dec fi_wait,x
:       lda fi_flash,x
        beq :+
        dec fi_flash,x
:       jsr to_player
        jsr dist8
        ldx fi
        ldy #0
        cmp #220
        bcs :+
        lda _fi_flags,x
        bmi :+
        lda _fi_st,x
        cmp #FALLING
        beq :+
        iny
:       tya
        sta _fi_near,x
        ldy #FT_TACTIC
        lda (rec),y
        cmp #2
        bne :+
        lda _fi_st,x
        cmp #FALLING
        beq :+
        jsr il2_gunner
:       jsr act

        ldx fi                  ; the ground ahead?
        lda _fi_st,x
        beq @out
        cmp #TAKEOFF
        beq @out
        cmp #FALLING
        beq @out
        lda #20
        sta ticks
        lda _fi_vyl,x
        ldy _fi_vyh,x
        pha
        tya
        tax
        pla
        jsr travel
        clc
        adc #30
        bcc :+
        inx
:       ldy fi
        clc
        adc _fi_yl,y
        sta far
        txa
        adc _fi_yh,y
        sta far+1
        bmi @out
        lda _band_y
        cmp far
        lda _band_y+1
        sbc far+1
        bcs @out
        lda _fi_vxl,y
        ldx _fi_vxh,y
        jsr travel
        ldy fi
        clc
        adc _fi_xl,y
        pha
        txa
        adc _fi_xh,y
        tax
        pla
        jsr inside
        jsr _ground_y
        cmp far
        txa
        sbc far+1
        bcs @out
        ldx fi
        lda #25
        jmp climb_by
@out:   rts

act:    ldx fi
        lda _fi_st,x
        asl a
        tay
        lda states-1,y
        pha
        lda states-2,y
        pha
        rts
.endproc

.proc takeoff
        lda _fi_flags,x
        and #F_GROUND
        bne @out
        lda #11
        jsr climb_by
        jsr altitude
        cpx #0
        bmi @out
        bne @up
        cmp #41
        bcc @out
@up:    ldx fi
        lda #CLIMB
        jmp state
@out:   rts
.endproc

; X:A = the height of fighter fi over the ground
.proc altitude
        ldx fi
        jsr ground
        ldy fi
        sec
        sbc _fi_yl,y
        pha
        txa
        sbc _fi_yh,y
        tax
        pla
        rts
.endproc

.proc climb
        lda #16
        jsr climb_by
        lda _pl_dead
        bne @up
        lda _fi_t,x
        cmp #76
        bcs @up
        jsr to_player
        jsr dist8
        cmp #160
        bcc @up
        jsr _flight_alt         ; up to his height, but 120 to 600
        ldy #FT_TACTIC
        sta far
        stx far+1
        lda (rec),y
        cmp #1
        bne :+
        lda #60
        jsr further
:       ldy far
        ldx far+1
        bmi @low
        bne :+
        cpy #120
        bcs :+
@low:   ldy #120
        ldx #0
:       cpy #<600
        txa
        sbc #>600
        bcc :+
        ldy #<600
        ldx #>600
:       sty far
        stx far+1
        jsr altitude
        cmp far
        txa
        sbc far+1
        bvc :+
        eor #$80
:       bmi @out
@up:    ldx fi
        lda #CHASE
        jmp state
@out:   rts
.endproc

.proc chasing
        lda _fi_flags,x
        bpl @soviet
        lda _fi_ammo,x
        bne :+
        lda #LEAVE
        jsr state
        lda #<goes
        ldx #>goes
        jmp _hud_message
:       ldy _fi_tgt,x
        lda _fi_t,x
        and #7
        bne :+
        jsr escort_pick
        sta _fi_tgt,x
        tay
:       cpy #NONE
        beq @back
        jsr fights
        bcs :+
@back:  lda #IN_FORMATION
        jmp state
:       lda #255
        sta _fi_thr,x
        bne @fighter

@soviet: jsr soviet_pick
        lda _fi_ammo,x
        beq @leave
        ldy _fi_tgt,x
        cpy #NONE
        bne @fighter
        lda _pl_dead
        bne @leave
        lda _fl_vx
        sta far
        lda _fl_vx+1
        sta far+1
        lda _fl_vy
        sta err
        lda _fl_vy+1
        sta err+1
        jsr to_player
        jmp chase
@fighter:
        jsr to_fighter
        tya
        tax
        jsr own_speed
        ldx fi
        jmp chase
@leave: lda #LEAVE
        jmp state
.endproc

.proc escorting
        lda _fi_ammo,x
        beq @form
        jsr escort_pick
        cmp #NONE
        beq @form
        sta _fi_tgt,x
        lda #0
        sta _fi_dist,x
        sta fi_pass,x
        lda #CHASE
        jmp state
@form:  jmp formation
.endproc

.proc leave
        ldy _fi_unit,x
        cpy #NONE
        beq @home
        lda _un_xl,y            ; a target of the mission: it stays over
        sta far                 ; its field
        lda _un_xh,y
        sta far+1
        lda #160
        jsr circle
        lda _fi_ammo,x
        beq @out
        lda _pl_dead
        ora _fl_ground
        bne @out
        lda _fi_t,x
        cmp #13
        bcc @out
        lda #255
        sta _fi_thr,x
        lda #CHASE
        jmp state
@home:  lda _world_w+1          ; to the nearer end of the map
        lsr a
        sta t1
        lda _world_w
        ror a
        sta t0
        lda _fi_xl,x
        cmp t0
        lda _fi_xh,x
        sbc t1
        lda #7
        bcs :+
        lda #128-7
:       sta _fi_want,x
        lda _fi_xh,x
        bmi @gone
        bne :+
        lda _fi_xl,x
        cmp #200
        bcc @gone
:       lda _world_w
        sec
        sbc #200
        sta t0
        lda _world_w+1
        sbc #0
        sta t1
        lda t0
        cmp _fi_xl,x
        lda t1
        sbc _fi_xh,x
        bcs @out
@gone:  jmp gone
@out:   rts
.endproc

.proc falling
        lda #<-50
        jsr climb_by
        jsr place
        lda #23
        jmp _fx_puff
.endproc

; ---- the Stuka's gunner
.proc gunner
        lda rg_pause
        beq :+
        dec rg_pause
        rts
:       jsr gunner_ready
        beq @none
        lda #NONE
        sta best
        lda #171
        sta best_d
        lda #N-1
        sta fi
@next:  ldx fi
        lda _fi_near,x
        beq @no
        lda _fi_flags,x
        and #F_GROUND
        bne @no
        jsr to_player
        jsr dist8
        cmp best_d
        bcs @no
        sta d8
        jsr bearing
        sec
        sbc #128-7
        cmp #53+7+1
        bcs @no
        lda d8
        sta best_d
        lda fi
        sta best
@no:    dec fi
        bpl @next
        ldx best
        bpl @fire
@none:  rts

@fire:  jsr to_player           ; seen from the Stuka: the rounds keep its
        ldx #2                  ; speed
@minus: lda #0
        sec
        sbc dx,x
        sta dx,x
        lda #0
        sbc dx+1,x
        sta dx+1,x
        dex
        dex
        bpl @minus
        lda best_d              ; distance * 3/32 + 1
        lsr a
        clc
        adc best_d
        ror a
        lsr a
        lsr a
        lsr a
        clc
        adc #1
        sta ticks
        ldy best
        lda _fi_vxl,y
        sec
        sbc _fl_vx
        pha
        lda _fi_vxh,y
        sbc _fl_vx+1
        tax
        pla
        jsr travel
        ldy #0
        jsr add_d
        ldy best
        lda _fi_vyl,y
        sec
        sbc _fl_vy
        pha
        lda _fi_vyh,y
        sbc _fl_vy+1
        tax
        pla
        jsr travel
        ldy #2
        jsr add_d
        lda best_d
        lsr a
        lsr a
        lsr a
        lsr a
        clc
        adc #6
        ldx _pl_gunner
        cpx #50                 ; wounded
        bcs :+
        asl a
:       sta count
        ldy #0
        jsr miss
        ldy #2
        jsr miss
        ldx #1
@same:  lda _fl_vx,x
        sta far,x
        lda _fl_vy,x
        sta err,x
        lda _fl_x,x
        sta _pn_x,x
        sta _g_x,x
        lda _fl_y,x
        sta _pn_y,x
        dex
        bpl @same
        lda _pn_y
        sec
        sbc #2
        sta _pn_y
        bcs :+
        dec _pn_y+1
:       jsr direction
        ldy #11
        jsr launch
        lda _fd+D_REAR
        sta _pn_kind
        lda #BULLET
        jsr _proj_new
        cmp #NONE
        beq @out
        tax
        lda #18
        sta _pr_life,x
        lda #1
        sta _pr_pen,x
        lda #SFX_MG
        jsr _sfx_at
        dec rg_burst
        bne @out
        lda #8
        sta rg_burst
        lda #3
        sta rg_pause
        dec _rg_ammo
@out:   rts

; dx or dy (Y) += 0 to 2 * count - 1, less count
miss:   sty t0
        lda count
        asl a
        jsr _rng_to
        ldy t0
        ldx #0
        sec
        sbc count
        bcs :+
        dex
:       jmp add_d
.endproc

; void fighters_tick(void)
.proc _fighters_tick
        lda _opt_aa
        bne :+
        rts
:       lda _g_tick
        and #3
        cmp #3
        bne @all
        jsr scramble_tick
        lda escort
        beq @all
        lda _pl_dead
        ora _fl_ground
        bne @all
        jsr _flight_alt
        cpx #0
        bmi @all
        bne :+
        cmp #61
        bcc @all
:       jsr escort_join
@all:   lda _fi_n
        beq @out
        ldx #0
@next:  stx fi
        lda _fi_st,x
        beq @done
        jsr move
        lda fi
        clc
        adc #Y_
        tax
        jsr move
        ldx fi
        txa
        clc
        adc _g_tick
        and #3
        beq @think
        lsr a
        bcc @moved
        jsr physics
        jmp @moved
@think: jsr think
@moved: ldx fi
        lda _fi_near,x          ; does it touch the Stuka?
        beq @done
        lda _pl_dead
        bne @done
        jsr to_player
        lda #8
        ldx #0
        jsr within
        bcs @done
        lda #6
        ldx #2
        jsr within
        bcs @done
        lda #30
        jsr _player_hit
        ldx fi
        lda #0
        sta whose
        lda #255
        jsr hurt
@done:  ldx fi
        inx
        cpx #N
        bne @next
        lda _g_tick
        and #3
        cmp #2
        bne @out
        jmp gunner
@out:   rts

move:   lda _fi_xf,x            ; X = fi, or fi + Y_
        clc
        adc _fi_vxl,x
        sta _fi_xf,x
        lda _fi_vxh,x
        bmi @back
        adc _fi_xl,x
        sta _fi_xl,x
        bcc :+
        inc _fi_xh,x
:       rts
@back:  adc _fi_xl,x
        sta _fi_xl,x
        bcs :+
        dec _fi_xh,x
:       rts
.endproc

; void fighters_draw(void): one sprite each, from the last one down
.proc _fighters_draw
        lda #6
        sta _fx_slots
        lda _pend+P_MSB
        and #3
        sta _pend+P_MSB
        lda _pend+P_EN
        and #3
        sta _pend+P_EN
        lda #0
        sta _pend+P_BIG
        lda #$FC
        sta _pend+P_MC
        lda _fi_n
        beq out
        lda _view_dark
        cmp #4
        beq out
        ldx #0
loop:   lda _fi_st,x
        beq next
        lda _fi_xl,x
        sec
        sbc _view_x
        tay
        lda _fi_xh,x
        sbc _view_x+1
        sta t1
        tya
        clc
        adc #SPR_X-12
        sta t0
        lda t1
        adc #0
        sta t1
        beq @y
        cmp #1
        bne next
        lda t0
        cmp #<344
        bcs next
@y:     lda _fi_yl,x
        clc
        sbc _view_y             ; - 1
        tay
        lda _fi_yh,x
        sbc _view_y+1
        sta err
        tya
        sec
        sbc #9
        tay
        lda err
        sbc #0
        beq d_in
        cmp #$FF
        bne next
        cpy #256-20             ; partly above the view
        bcs d_put
next:   inx
        cpx #N
        bne loop
out:    rts
d_in:    cpy #VIEW_H-20
        bcs next
        cpy #VIEW_H-23          ; never into the panel
        bcc d_put
        ldy #VIEW_H-23
d_put:   tya
        clc
        adc #SPR_Y
        pha
        dec _fx_slots
        lda _fx_slots
        asl a
        tay
        pla
        sta _pend+P_XY+5,y
        lda t0
        sta _pend+P_XY+4,y
        ldy _fx_slots
        lda t1
        beq :+
        lda bit_,y
        ora _pend+P_MSB
        sta _pend+P_MSB
:       lda bit_,y
        ora _pend+P_EN
        sta _pend+P_EN
        lda bit_,y              ; one colour, fine pixels
        eor _pend+P_MC
        sta _pend+P_MC
        lda fi_flash,x
        beq :+
        lda #1
        bne d_col
:       lda _fi_flags,x
        asl a
        lda #5
        bcc d_col
        lda #12
d_col:   sta _pend+P_COL,y
        lda _fi_type,x          ; the picture: 32 headings, or 16
        asl a
        asl a
        asl a
        asl a
        sta t1
        lda FSET
        bpl d_fine
        lda _fi_ang,x
        clc
        adc #8
        lsr a
        jmp d_ptr
d_fine:  asl t1
        lda _fi_ang,x
        clc
        adc #4
d_ptr:   lsr a
        lsr a
        lsr a
        ora t1
        ora #128
        sta _spr_fx,y
        jmp next
.endproc
