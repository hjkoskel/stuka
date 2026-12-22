;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; player.s -- the player's aircraft (player64.h), its guns and bombs
; (arms64.h). Reference: host/player_host.c, host/arms_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _player_start, _player_tick, _player_draw, _player_hit
        .export _engine_damage, _airframe_damage
        .export _pl_dead, _pl_airframe, _pl_engine, _pl_autopull, _pl_warn
        .export _pl_bombs, _pl_bomb_hits, _pl_gunner, _pl_leak, _pl_fire
        .export _pl_controls, _pl_lost, _pl_score, _pl_hits, _pl_dive
        .export angle, belly, push_x, push_y    ; for aim.s
        .export _ar_rounds, _ar_centre, _ar_wings, _ar_shown
        .import _fd, _fl_x, _fl_y, _fl_ang, _fl_spd8, _fl_speed, _fl_vx, _fl_vy
        .import _fl_ud, _fl_brakes, _fl_throttle, _fl_fuel, _fl_extra, _fl_power
        .import _fl_turn, _fl_blackout, _fl_ground, _fl_stalled
        .import _flight_on_ground, _flight_load, _flight_step, _flight_flip
        .import _flight_heading, _flight_alt, _flight_dive
        .import _rg_ammo, _ms_lost, _rules_go_on, _news, _hud_message
        .import _sfx, _fx_boom, _fx_fire, _fx_dust, _fx_puff, _fx_shake
        .import _opt_flags, _g_tick, _g_busy, _view_dark, _pend, _spr_frame, _spr_flip
        .import _sprite_player, _cam_bomb
        .import _proj_new, _pr_pen, _pr_life, _pr_crutch, _pr_cdx, _pr_cdy
        .import _bomb_mass, _contact_x, _contact_y, _gun_damage, _gun_pen
        .import _gun_life, _gun_cool, _gun_use, _gun_speed
        .import _m_sin, _m_cos, _mul16_8, _rng, divide, umul8
        .importzp _in_bits, _in_keys, _in_presses, _view_x, _view_y
        .importzp _m_a, _m_b, _m_ang, _g_x, _g_y, plo
        .importzp _pn_x, _pn_y, _pn_vx, _pn_vy, _pn_kind

MISSION  = $A000                ; mission64.h
START_X  = MISSION+16
HOME_X0  = MISSION+18
HOME_X1  = MISSION+20
SAY_START = MISSION+73

D_CD_BRAKE = 22                 ; PlaneData (tables.h)
D_VSTALL = 26
D_VNE    = 28
D_FUEL   = 30
D_AIRFRAME = 32
D_ENGINE = 33
D_GUN    = 39
D_ROUNDS = 40
D_GUN2   = 42
D_ROUNDS2 = 43
D_CENTRE = 45
D_WING   = 46
D_WING_N = 47
D_RACK   = 48
D_REAR   = 49
D_REAR_N = 50

OPT_MANUAL = 2                  ; game.h
IN_UP    = $01                  ; hw.h
IN_DOWN  = $02
IN_SIDES = $0C
IN_FIRE  = $10
KEY_SPACE = $04
KEY_CBM  = $08
WARN_PULLUP    = $01            ; player64.h
WARN_OVERSPEED = $02
WARN_STALL     = $04
WARN_FUEL      = $08
WARN_BRAKE     = $10
WARN_PROP      = $20
FL_LANDED  = $01                ; flight64.h
FL_TOOKOFF = $02
FL_CRASH   = $04
FL_WATER   = $08
FL_EDGE    = $10
SFX_MG = 0                      ; sound64.h
SFX_CANNON = 1
SFX_RELEASE = 2
SFX_BRAKES = 3
SFX_HIT = 4
SFX_SPLASH = 5
SFX_CRASH = 9
P_EN    = 31                    ; view.h
P_MSB   = 32
P_XY    = 34
BULLET  = 1                     ; weapons64.h
BOMB    = 2
NONE    = 255
GUN_BK37 = 1
GUN_MK108 = 5
CP_WHEEL = 0
CP_NOSE = 64

PULLOUT_ALT  = 95               ; px = 570 m
PULLOUT_DIVE = 45
FIRE_OUT     = 39               ; ticks of a fast dive blow a fire out
CRUTCH_TICKS = 3                ; 1.2 px per tick, at 60 % of the PC's size
TAP_TICKS    = 7

.segment "BSS"
_pl_dead: .res 1
_pl_airframe: .res 1
_pl_engine: .res 1
_pl_autopull: .res 1
_pl_warn: .res 1
_pl_bombs: .res 1
_pl_bomb_hits: .res 1
_pl_gunner: .res 1
_pl_leak: .res 1
_pl_fire: .res 1
_pl_controls: .res 1
_pl_lost: .res 1
_pl_score: .res 2
_pl_hits: .res 2
_pl_dive: .res 1
held_bits: .res 1               ; last tick's, for new presses
held_keys: .res 1
stress: .res 1                  ; overspeed damage, in fifths
service: .res 1
reload: .res 1                  ; flight_load() before the next step
weak:   .res 1                  ; an airframe below 40 % turns worse
near_vne: .res 2                ; the overspeed warning
fast:   .res 2                  ; from here a dive blows a fire out
near_stall: .res 2
low_fuel: .res 2
burn5:  .res 1
burn20: .res 1
alt:    .res 2
amount: .res 1
hit:    .res 1
tmp:    .res 2
events: .res 1

_ar_rounds: .res 4
_ar_centre: .res 1
_ar_wings: .res 1
_ar_shown: .res 1
gun:    .res 2
side:   .res 2
cool:   .res 2
tap_age: .res 1
no_guns: .res 1
held_space: .res 1
lighter: .res 1                 ; something was released: weigh in the next tick
k:      .res 1                  ; the guns at work
armed:  .res 1
drop:   .res 1
dive:   .res 1
last:   .res 1                  ; the bomb just released
push_x: .res 2
push_y: .res 2

.segment "RODATA"
turns:  .byte 0, 192, 144       ; 256, * 3/4, * 3/4 (fl_turn)

.macro message label, text
        .local s, over
        .segment "RODATA"
s:      .byte text, 0
        .segment "CODE"
label   = * - says
        .word s
.endmacro

.segment "CODE"
says:
message M_BRAKES, "NO DIVE BRAKES"
message M_FAILURE, "AIRFRAME FAILURE"
message M_GLIDE, "ENGINE DEAD: GLIDE"
message M_TANK, "FUEL TANK HIT"
message M_FIRE, "ON FIRE! DIVE!"
message M_CONTROLS, "CONTROLS DAMAGED"
message M_WOUNDED, "GUNNER WOUNDED"
message M_KILLED, "GUNNER KILLED"
message M_OUT, "FIRE OUT"
message M_CRASHED, "CRASHED"
message M_RIVER, "DITCHED IN THE RIVER"
message M_LANDED, "LANDED. PUSH: BRAKE"
message M_AIRBORNE, "AIRBORNE"
message M_LEAVING, "LEAVING COMBAT AREA"
message M_REARMED, "REARMED, REFUELLED"
message M_PROPELLER, "BOMB HIT PROPELLER!"

; message Y
.proc say
        lda says,y
        ldx says+1,y
        jmp _hud_message
.endproc

; g_x, g_y = the aircraft, A px lower
.proc here
        ldx #0
        cmp #$80
        bcc :+
        dex
        clc
:       adc _fl_y
        sta _g_y
        txa
        adc _fl_y+1
        sta _g_y+1
        lda _fl_x
        sta _g_x
        lda _fl_x+1
        sta _g_x+1
        rts
.endproc

; all repaired
.proc repair
        lda _fd+D_AIRFRAME
        sta _pl_airframe
        lda _fd+D_ENGINE
        sta _pl_engine
        lda _fd+D_REAR
        beq :+
        lda #100
:       sta _pl_gunner
        lda _fd+D_REAR_N
        sta _rg_ammo
        lda _fd+D_FUEL
        sta _fl_fuel
        lda _fd+D_FUEL+1
        sta _fl_fuel+1
        lda #0
        sta _pl_leak
        sta _pl_fire
        sta _pl_controls
        sta _fl_power
        sta _fl_turn
        lda #1
        sta _fl_power+1
        sta _fl_turn+1
.endproc                        ; falls through
; full load
.proc arms_rearm
        ldx #1
:       lda _fd+D_ROUNDS,x
        sta _ar_rounds,x
        lda _fd+D_ROUNDS2,x
        sta _ar_rounds+2,x
        lda #0
        sta cool,x
        sta side,x
        dex
        bpl :-
        sta _ar_shown
        stx tap_age             ; 255
        stx no_guns             ; until the trigger is pressed anew
        stx held_space
        lda _fd+D_GUN
        sta gun
        lda _fd+D_GUN2
        sta gun+1
        lda _fd+D_CENTRE
        sta _ar_centre
        lda _fd+D_WING_N
        sta _ar_wings
.endproc                        ; falls through
; what it carries, in fl_extra
.proc weigh
        lda #0
        sta lighter
        sta _fl_extra+1
        ldx _ar_centre
        cpx #NONE
        beq :+
        lda _bomb_mass,x
:       sta _fl_extra
        ldy _ar_wings
        beq :+
        ldx _fd+D_WING
        lda _bomb_mass,x
        jsr umul8
        tax
        lda plo
        jsr more
:       lda #30                 ; the pods of the BK 37 are heavy
        ldy gun
        cpy #GUN_BK37
        beq :+
        ldy #0
        jsr hundreds
:       ldx #0
        jsr more
        ldy #2
        jsr hundreds
        ldx #0
        jsr more
        jmp _flight_load
more:   clc
        adc _fl_extra
        sta _fl_extra
        txa
        adc _fl_extra+1
        sta _fl_extra+1
        rts
hundreds:
        lda _ar_rounds,y
        sta _m_a
        lda _ar_rounds+1,y
        sta _m_a+1
        lda #100
        jsr divide
        lda _m_a
        rts
.endproc

; void player_start(void)
.proc _player_start
        lda START_X+1
        asl a
        lda #0
        rol a
        tay                     ; facing left
        lda START_X+1
        and #$7F
        tax
        lda START_X
        jsr _flight_on_ground
        lda _fd+D_AIRFRAME
        asl a
        sta _m_a
        lda #0
        rol a
        sta _m_a+1
        lda #5
        jsr divide
        lda _m_a
        sta weak

        ldx #1                  ; vne / 4, vne / 16, fuel / 8
:       lda _fd+D_VNE,x
        sta _m_a,x
        lda _fd+D_FUEL,x
        sta low_fuel,x
        dex
        bpl :-
        ldy #3
:       lsr low_fuel+1
        ror low_fuel
        dey
        bne :-
        jsr quarter
        lda _fd+D_VNE
        sec
        sbc _m_a
        sta fast
        lda _fd+D_VNE+1
        sbc _m_a+1
        sta fast+1
        jsr quarter
        lda _fd+D_VNE
        sec
        sbc _m_a
        sta near_vne
        lda _fd+D_VNE+1
        sbc _m_a+1
        sta near_vne+1
        lda fast
        clc
        adc _m_a
        sta fast
        lda fast+1
        adc _m_a+1
        sta fast+1
        lda _fd+D_VSTALL
        clc
        adc #120
        sta near_stall
        lda _fd+D_VSTALL+1
        adc #0
        sta near_stall+1

        jsr repair
        ldx #0
        stx _pl_dead
        stx _pl_autopull
        stx _pl_warn
        stx _pl_dive
        stx stress
        stx service
        dex
        stx held_bits
        stx held_keys
        lda SAY_START
        ldx SAY_START+1
        jmp _news
quarter:
        lsr _m_a+1
        ror _m_a
        lsr _m_a+1
        ror _m_a
        rts
.endproc

.proc controls
        lda _in_keys            ; the throttle
        lsr a
        bcc @minus
        lda _fl_throttle+1
        bne @flip
        lda _fl_throttle
        adc #9                  ; and the carry
        bcc @set
        inc _fl_throttle+1
        lda #0
        beq @set
@minus: lsr a
        bcc @flip
        lda _fl_throttle+1
        bne @less
        lda _fl_throttle
        beq @flip
@less:  lda _fl_throttle
        sec
        sbc #10
        bcs :+
        ldx _fl_throttle+1      ; from 256
        bne :+
        txa
:       ldx #0
        stx _fl_throttle+1
@set:   sta _fl_throttle
        lda #1
        sta reload
@flip:  lda held_bits
        eor #$FF
        and _in_bits
        and #IN_SIDES
        beq :+
        jsr _flight_flip
:       lda _in_bits
        sta held_bits
        lda held_keys
        eor #$FF
        ldx _in_keys
        stx held_keys
        and _in_keys
        and #KEY_CBM
        beq @out
        lda _fl_ground
        bne @out
        lda _fd+D_CD_BRAKE
        ora _fd+D_CD_BRAKE+1
        beq @none
        lda _fl_brakes
        eor #1
        sta _fl_brakes
        lda #SFX_BRAKES
        jmp _sfx
@none:  ldy #M_BRAKES
        jmp say
@out:   rts
.endproc

; A: into water?
.proc crash
        pha
        lda #1
        sta _pl_dead
        inc _pl_lost
        lda #0
        sta _pl_autopull
        sta _fl_vx
        sta _fl_vx+1
        sta _fl_vy
        sta _fl_vy+1
        jsr here
        pla
        beq @boom
        jsr _fx_dust
        lda #SFX_SPLASH
        jmp _sfx
@boom:  lda #1
        jsr _fx_boom
        jsr _flight_alt         ; below 12
        cpx #0
        bmi @fire
        bne :+
        cmp #12
        bcs :+
@fire:  lda #83
        jsr _fx_fire
:       lda #SFX_CRASH
        jmp _sfx
.endproc

; void __fastcall__ engine_damage(u8 amount)
.proc _engine_damage
        ldx _pl_dead
        bne @out
        tax
        beq @out
        sta amount
        lda _pl_engine
        sec
        sbc amount
        bcs :+
        lda #0
:       sta _pl_engine
        ldx #0
        cmp #0
        beq @set
        ldy #160                ; 96 + 160 * what is left
        jsr umul8
        sta _m_a+1
        lda plo
        sta _m_a
        lda _fd+D_ENGINE
        jsr divide
        ldx _m_a+1
        lda _m_a
        clc
        adc #96
        bcc @set
        inx
@set:   sta _fl_power
        stx _fl_power+1
        lda #1
        sta reload
@out:   rts
.endproc

; void __fastcall__ airframe_damage(u8 amount)
.proc _airframe_damage
        ldx _pl_dead
        bne @out
        tax
        beq @out
        sta amount
        lda _pl_airframe
        sec
        sbc amount
        beq @gone
        bcs @left
@gone:  lda #0
        sta _pl_airframe
        ldy #M_FAILURE
        jsr say
        lda #0
        jmp crash
@left:  sta _pl_airframe
        ldx #0                  ; how it turns
        ldy _pl_controls
        beq :+
        inx
:       cmp weak
        bcs :+
        inx
:       lda turns,x
        cmp _fl_turn
        beq @out
        sta _fl_turn
        lda #0
        cpx #1
        bcs :+
        lda #1
:       sta _fl_turn+1
        lda #1
        sta reload
@out:   rts
.endproc

; void __fastcall__ player_hit(u8 amount): something breaks
.proc _player_hit
        sta hit
        jsr _rng                ; the PC's percentages
        ldx _pl_dead
        bne @out
        inc _pl_hits
        bne :+
        inc _pl_hits+1
:       pha
        lda _opt_flags
        lsr a                   ; OPT_EASY: two thirds
        bcc :+
        lda hit
        cmp #2
        bcc :+
        ldy #171
        jsr umul8
        sta hit
:       pla
        cmp #128
        bcc @frame
        cmp #166
        bcc @engine
        cmp #210
        bcc @tank
        cmp #236
        jcc @controls
        lda _pl_gunner
        beq @frame
        lda hit
        asl a
        clc
        adc hit
        sta hit
        ldy #M_WOUNDED
        lda _pl_gunner
        sec
        sbc hit
        beq @dead
        bcs :+
@dead:  ldy #M_KILLED
        lda #0
:       sta _pl_gunner
        jmp say
@frame: lda hit
        jmp _airframe_damage
@engine: lda hit
        jsr _engine_damage
        lda _pl_engine
        bne @out
        ldy #M_GLIDE
        jmp say
@out:   rts
@tank:  lda _pl_leak
        bne :+
        ldy #M_TANK
        jsr say
:       lda hit
        lsr a
        lsr a
        sec
        adc _pl_leak
        cmp #13
        bcc :+
        lda #12
:       sta _pl_leak
        lda _pl_fire
        bne @half
        jsr _rng
        sta tmp
        lda hit                 ; 26 + 2 1/2 * the amount
        lsr a
        clc
        adc #26
        clc
        adc hit
        clc
        adc hit
        cmp tmp
        beq @half
        bcc @half
        lda #1
        sta _pl_fire
        ldy #M_FIRE
        jsr say
        jmp @half
@controls:
        lda _pl_controls
        bne @half
        inc _pl_controls
        ldy #M_CONTROLS
        jsr say
@half:  lda hit
        lsr a
        jmp _airframe_damage
.endproc

; leaks and fire, every tick
.proc wear
        lda _pl_leak
        beq @fire
        lsr a
        lsr a
        clc
        adc _pl_leak
        sta tmp
        lda _fl_fuel
        sec
        sbc tmp
        tax
        lda _fl_fuel+1
        sbc #0
        bcs :+
        lda #0
        tax
:       stx _fl_fuel
        sta _fl_fuel+1
        lda _g_tick
        and #7
        bne @fire
        lda #3
        jsr here
        jsr _fx_dust
@fire:  lda _pl_fire
        bne @burns
        lda _fd+D_ENGINE        ; a damaged engine smokes
        lsr a
        cmp _pl_engine
        beq @out
        bcc @out
        lda _g_tick
        and #7
        bne @out
        jsr here
        lda #7
        jmp _fx_puff
@out:   rts
@burns: inc burn5
        lda burn5
        cmp #5
        bcc @blow
        lda #0
        sta burn5
        lda #1
        jsr _airframe_damage
        inc burn20
        lda burn20
        and #3
        bne @blow
        sta burn20
        lda #1
        jsr _engine_damage
@blow:  lda fast
        cmp _fl_speed
        lda fast+1
        sbc _fl_speed+1
        bcs @slow
        inc _pl_fire
        lda _pl_fire
        cmp #FIRE_OUT
        bne @puff
        lda #0
        sta _pl_fire
        ldy #M_OUT
        jsr say
        jmp @puff
@slow:  lda _pl_fire
        cmp #2
        bcc @puff
        dec _pl_fire
@puff:  lda _g_tick
        and #3
        bne @out
        lda #<-2
        jsr here
        lda #23
        jmp _fx_puff
.endproc

; Z clear: there is something to do for the ground crew
.proc needs_service
        lda _pl_leak
        ora _pl_controls
        bne @yes
        lda _fl_fuel
        cmp _fd+D_FUEL
        bne @yes
        lda _fl_fuel+1
        cmp _fd+D_FUEL+1
        bne @yes
        lda _pl_airframe
        cmp _fd+D_AIRFRAME
        bne @yes
        lda _pl_engine
        cmp _fd+D_ENGINE
        bne @yes
        lda _ar_centre
        cmp _fd+D_CENTRE
        bne @yes
        lda _ar_wings
        cmp _fd+D_WING_N
        bne @yes
        ldx #1
@rounds: lda _ar_rounds,x
        cmp _fd+D_ROUNDS,x
        bne @yes
        lda _ar_rounds+2,x
        cmp _fd+D_ROUNDS2,x
        bne @yes
        dex
        bpl @rounds
        inx                     ; 0
@yes:   rts
.endproc

.proc overspeed
        lda _fl_speed
        sec
        sbc _fd+D_VNE
        tay
        lda _fl_speed+1
        sbc _fd+D_VNE+1
        tax
@more:  jsr three
        tya                     ; for every 200
        sec
        sbc #200
        tay
        txa
        sbc #0
        tax
        bcs @more
        ldx #0
        lda stress
@fifth: cmp #5
        bcc :+
        sbc #5
        inx
        bne @fifth
:       sta stress
        txa
        pha
        lda #2
        jsr _fx_shake
        pla
        jmp _airframe_damage
three:  lda stress
        clc
        adc #3
        sta stress
        rts
.endproc

.proc warnings
        ldy #0
        lda _fl_ground
        bne @rolls
        lda _pl_dive            ; the ground is less than 2 seconds away
        bmi @speed
        cmp #16
        bcc @speed
        lda _fl_vy+1
        bmi @speed
        sta _m_a+1
        lda _fl_vy
        sta _m_a
        cmp #78
        lda _m_a+1
        sbc #0
        bcc @speed
        lda #<1344
        sta _m_b
        lda #>1344
        sta _m_b+1
        jsr _mul16_8
        stx tmp+1
        ldx #5
:       lsr tmp+1
        ror a
        dex
        bne :-
        sta tmp
        lda alt
        cmp tmp
        lda alt+1
        sbc tmp+1
        ldy #0
        bcs @speed
        ldy #WARN_PULLUP
@speed: lda near_vne
        cmp _fl_speed
        lda near_vne+1
        sbc _fl_speed+1
        bcs :+
        tya
        ora #WARN_OVERSPEED
        tay
:       lda _fl_stalled
        bne @stall
        lda _fl_speed
        cmp near_stall
        lda _fl_speed+1
        sbc near_stall+1
        bcs @fuel
@stall: tya
        ora #WARN_STALL
        tay
        bne @fuel
@rolls: lda #<600
        cmp _fl_speed
        lda #>600
        sbc _fl_speed+1
        bcs @fuel
        lda _fl_throttle+1
        bne @fuel
        lda _fl_throttle
        bmi @fuel
        lda _in_bits
        lsr a
        bcs @fuel
        ldy #WARN_BRAKE
@fuel:  lda _fl_fuel
        cmp low_fuel
        lda _fl_fuel+1
        sbc low_fuel+1
        bcs :+
        tya
        ora #WARN_FUEL
        tay
:       sty _pl_warn
        lda _fl_ground
        bne @out
        lda _fl_brakes          ; about to release a bomb?
        beq @out
        jsr angle
        jsr swings
        bcs @out
        lda _pl_warn
        ora #WARN_PROP
        sta _pl_warn
@out:   rts
.endproc

; carry clear: there is a bomb on the crutch, and the aircraft is so far past
; vertical (m_ang) that it would swing into the propeller
.proc swings
        sec
        lda _ar_centre
        cmp #NONE
        beq @out                ; C is set
        lda _fd+D_RACK
        bne @clear
        sta _m_a
        lda #>16384
        sta _m_a+1
        jsr belly
        lda push_y+1            ; below -1400?
        bpl @clear
        lda push_y
        cmp #<-1400
        lda push_y+1
        sbc #>-1400
        rts
@clear: sec
@out:   rts
.endproc

; void player_tick(void)
.proc _player_tick
        lda _pl_dead
        beq @alive
        cmp #60                 ; that ends the mission (rules.h), unless he
        bcs :+                  ; takes another aircraft
        inc _pl_dead
        rts
:       lda _in_presses
        beq :+
        lda _ms_lost
        beq :+
        jsr _rules_go_on
        jmp _player_start
:       rts

@alive: jsr controls
        jsr _flight_dive
        sta _pl_dive
        jsr _flight_alt
        sta alt
        stx alt+1
        lda _pl_autopull
        bne @auto
        lda _opt_flags
        and #OPT_MANUAL
        ora _fl_ground
        bne @manual
        lda _fl_brakes
        beq @manual
        lda _pl_dive
        bmi @manual
        cmp #PULLOUT_DIVE
        bcc @manual
        lda alt+1
        bmi @starts
        bne @manual
        lda alt
        cmp #PULLOUT_ALT
        bcs @manual
@starts: inc _pl_autopull
@auto:  lda _in_bits
        lsr a
        bcc @pulls
        jsr black
        bcs @pulls
        lda #0                  ; the pilot overrides it
        sta _pl_autopull
@manual:
        jsr black
        lda #0
        bcs @pitch
        lda _in_bits
        lsr a
        bcs @push               ; on the ground: the wheel brakes
        and #IN_DOWN/2
        jmp @pitch
@push:  lda #$FF
        bmi @pitch
@pulls: lda _pl_dive
        bpl @pull
        cmp #<-7
        bcs @pull
        lda #0                  ; it climbs by 8 degrees
        sta _pl_autopull
        sta _fl_brakes
        sta _fl_throttle
        lda #1
        sta _fl_throttle+1
        sta reload
@pull:  lda #1
@pitch: pha

        lda reload
        beq :+
        lda #0
        sta reload
        jsr _flight_load
:       pla
        tax                     ; the stick: up or down
        lda _in_bits
        and #IN_UP
        sta tmp
        lda _in_keys
        and #KEY_CBM
        ora tmp
        jsr _flight_step
        sta events
        and #FL_CRASH
        beq @flies
        ldy #M_CRASHED
        lda events
        and #FL_WATER
        beq :+
        ldy #M_RIVER
:       pha
        jsr say
        pla
        jmp crash
@flies: lda events
        and #FL_LANDED
        beq :+
        ldy #M_LANDED
        jsr say
        lda #SFX_HIT
        jsr _sfx
        lda #0
        sta _pl_autopull
:       ldy #M_AIRBORNE
        lda events
        and #FL_TOOKOFF
        beq :+
        jsr say
:       ldy #M_LEAVING
        lda events
        and #FL_EDGE
        beq :+
        jsr say
:       lda _fd+D_VNE
        cmp _fl_speed
        lda _fd+D_VNE+1
        sbc _fl_speed+1
        bcs :+
        jsr overspeed
        lda _pl_dead
        bne out
:       jsr arms_tick
        lda _pl_dead
        bne out
        jsr wear
        lda _pl_dead
        bne out

        lda _fl_ground          ; at home?
        beq @no
        lda _fl_speed
        ora _fl_speed+1
        bne @no
        lda _fl_x
        cmp HOME_X0
        lda _fl_x+1
        sbc HOME_X0+1
        bcc @no
        lda HOME_X1
        cmp _fl_x
        lda HOME_X1+1
        sbc _fl_x+1
        bcc @no
        jsr needs_service
        beq @no
        inc service
        lda service
        cmp #50
        bne @warn
        jsr repair
        ldy #M_REARMED
        jsr say
        jmp @warn
@no:    lda #0
        sta service
@warn:  lda _g_tick             ; only the HUD and the horn need them
        lsr a
        bcc out
        jmp warnings
out:    rts

; carry set: the pilot is blacked out
black:  lda _fl_blackout+1
        lsr a                   ; 256
        bcs :+
        lda _fl_blackout
        cmp #224
:       rts
.endproc

; void player_draw(void)
.proc _player_draw
        lda _pl_dead
        jne @hide
        lda _view_dark
        cmp #4
        jeq @hide
        lda _fl_x               ; -16 to 320, + 16
        sec
        sbc _view_x
        tay
        lda _fl_x+1
        sbc _view_x+1
        tax
        tya
        clc
        adc #16
        sta tmp
        txa
        adc #0
        sta tmp+1
        beq @y
        cmp #1
        bne @hide
        lda tmp
        cmp #81
        bcs @hide
@y:     lda _fl_y               ; -16 to 149, + 16
        sec
        sbc _view_y
        tay
        lda _fl_y+1
        sbc _view_y+1
        tax
        tya
        clc
        adc #16
        tay
        txa
        adc #0
        bne @hide
        cpy #166
        bcs @hide
        tya
        adc #54-10-16
        sta _pend+P_XY+1
        sta _pend+P_XY+3
        lda tmp
        clc
        adc #31-12-16
        sta _pend+P_XY
        sta _pend+P_XY+2
        lda _pend+P_MSB
        and #$FC
        tax
        lda tmp+1
        adc #0
        beq :+
        inx
        inx
        inx
:       stx _pend+P_MSB
        jsr heading
        sta _spr_frame
        lda _fl_ud
        sta _spr_flip
        jsr _sprite_player
        lda _pend+P_EN
        ora #3
        bne @put
@hide:  lda _pend+P_EN
        and #$FC
@put:   sta _pend+P_EN
        rts
.endproc

; A = the picture of the heading, 0-31
.proc heading
        jsr _flight_heading
        ldx _fl_ud
        beq :+
        eor #$FF                ; 32 - A
        clc
        adc #33
        and #31
:       rts
.endproc

; ---- guns and bombs
; pn_x, pn_y = contact point A of the aircraft
.proc at_point
        sta tmp
        jsr heading
        clc
        adc tmp
        tay
        ldx #0
        lda _contact_x,y
        bpl :+
        dex
:       clc
        adc _fl_x
        sta _pn_x
        txa
        adc _fl_x+1
        sta _pn_x+1
        lda _contact_y,y
        ldx _fl_ud
        beq :+
        eor #$FF
        clc
        adc #1
:       ldx #0
        cmp #$80
        bcc :+
        dex
        clc
:       adc _fl_y
        sta _pn_y
        txa
        adc _fl_y+1
        sta _pn_y+1
        rts
.endproc

; the guns X
.proc fire
        lda cool,x
        beq :+
        bpl @out
:       stx k
        txa
        asl a
        tay
        lda _ar_rounds,y
        ora _ar_rounds+1,y
        bne @shoot
@out:   rts
@shoot: ldy gun,x
        lda _gun_cool,y
        clc
        adc cool,x
        sta cool,x
        lda _gun_damage,y
        sta _pn_kind
        tya
        asl a
        tay
        lda _gun_speed,y
        sta _m_a
        lda _gun_speed+1,y
        sta _m_a+1
        lda #CP_NOSE
        jsr at_point
        ldx k
        lda side,x
        beq :+
        inc _pn_y
        bne :+
        inc _pn_y+1
:       lda side,x
        eor #1
        sta side,x
        jsr angle
        jsr _m_cos
        clc
        adc _fl_vx
        sta _pn_vx
        txa
        adc _fl_vx+1
        sta _pn_vx+1
        jsr _m_sin
        sta tmp
        stx tmp+1
        lda _fl_vy
        sec
        sbc tmp
        sta _pn_vy
        lda _fl_vy+1
        sbc tmp+1
        sta _pn_vy+1
        lda #BULLET
        jsr _proj_new
        ldx k
        ldy gun,x
        cmp #NONE
        beq :+
        tax
        lda _gun_pen,y
        sta _pr_pen,x
        lda _gun_life,y
        sta _pr_life,x
:       lda k
        asl a
        tax
        lda _ar_rounds,x
        sec
        sbc _gun_use,y
        sta _ar_rounds,x
        lda _ar_rounds+1,x
        sbc #0
        bcs :+
        lda #0
        sta _ar_rounds,x
:       sta _ar_rounds+1,x
        lda _ar_shown
        and #1
        sta _ar_shown
        cpy #GUN_BK37
        beq @bk
        cpy #GUN_MK108
        beq @mk
        ldx k
        lda side,x
        beq :+
        lda #SFX_MG
        jmp _sfx
:       rts
@bk:    lda _fl_spd8            ; the recoil: 18 km/h and a kick on the nose
        sec
        sbc #<880
        tax
        lda _fl_spd8+1
        sbc #>880
        bcs :+
        lda #0
        tax
:       stx _fl_spd8
        sta _fl_spd8+1
        lda #<182
        ldx #>182
        ldy _fl_ud
        bne :+
        lda #<-182
        ldx #>-182
:       clc
        adc _fl_ang
        sta _fl_ang
        txa
        adc _fl_ang+1
        sta _fl_ang+1
        lda #2
        .byte $2C
@mk:    lda #1
        jsr _fx_shake
        lda #SFX_CANNON
        jmp _sfx
.endproc

.proc angle
        lda _fl_ang
        sta _m_ang
        lda _fl_ang+1
        sta _m_ang+1
        rts
.endproc

; push_x, push_y = m_a away from the belly
.proc belly
        jsr _m_sin
        jsr turned
        sta push_x
        stx push_x+1
        jsr _m_cos
        jsr turned
        sta push_y
        stx push_y+1
        rts
turned: ldy _fl_ud              ; X:A, negative if it flies on its back
        beq :+
        eor #$FF
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        tax
        tya
:       rts
.endproc

; releases a bomb of type A
.proc bomb
        sta _pn_kind
        lda _fl_vx
        clc
        adc push_x
        sta _pn_vx
        lda _fl_vx+1
        adc push_x+1
        sta _pn_vx+1
        lda _fl_vy
        clc
        adc push_y
        sta _pn_vy
        lda _fl_vy+1
        adc push_y+1
        sta _pn_vy+1
        lda #BOMB
        jsr _proj_new
        sta last
        inc _pl_bombs
        cmp #NONE
        beq :+
        tax
        lda _pl_dive            ; kept for the score
        bmi :+
        sta _pr_life,x
:       lda _pn_x
        clc
        adc #3
        sta _pn_x
        bcc :+
        inc _pn_x+1
:       rts
.endproc

.proc release
        lda _fl_brakes          ; a dive attack?
        beq :+
        lda #0
        ldx _pl_dive
        bmi :+
        cpx #PULLOUT_DIVE
        rol a
:       sta dive
        lda #CP_WHEEL
        jsr at_point
        jsr angle
        lda _ar_centre
        cmp #NONE
        jeq @wings
        lda _fd+D_RACK
        jne @wings
        jsr swings
        bcs @clear
        ldy #M_PROPELLER        ; past vertical the bomb swings into it
        jsr say
        ldx #3
:       lda _pn_x,x
        sta _g_x,x
        dex
        bpl :-
        lda #0
        jsr _fx_boom
        jsr no_centre
        lda #45
        jsr _engine_damage
        lda #20
        jmp _airframe_damage

@clear: jsr push
        lda _ar_centre
        jsr bomb
        ldx last
        inx
        beq @gone
        lda #CRUTCH_TICKS
        sta _pr_crutch-1,x
        lda #<307
        sta _m_a
        lda #>307
        sta _m_a+1
        jsr belly
        ldx #1
:       lda push_x,x
        sta _pr_cdx,x
        lda push_y,x
        sta _pr_cdy,x
        dex
        bpl :-
        lda dive                ; watch it fall while the automatic pull-out
        beq @gone               ; flies
        jsr _flight_alt
        cpx #0
        bmi @gone
        bne :+
        cmp #111
        bcc @gone
:       lda last
        sta _cam_bomb
@gone:  lda dive
        beq :+
        lda _opt_flags
        and #OPT_MANUAL
        bne :+
        lda dive
        sta _pl_autopull
:       jsr no_centre
        jmp @done

@wings: jsr push
        ldx #0
        jsr half
        ldx #2
        jsr half
        lda _ar_centre
        cmp #NONE
        beq @two
        jsr bomb
        jsr no_centre
        jmp @done
@two:   lda _fd+D_WING
        jsr bomb
        dec _ar_wings
        beq @done
        lda _fd+D_WING
        jsr bomb
        dec _ar_wings
@done:  lda #0
        sta _ar_shown
        lda #1
        sta lighter
        sta _g_busy
        lda #SFX_RELEASE
        jmp _sfx

no_centre:
        lda #NONE
        sta _ar_centre
        lda #0
        sta _ar_shown
        lda #1
        sta lighter
        rts
push:   lda #48
        sta _m_a
        lda #0
        sta _m_a+1
        jmp belly
half:   lda push_x+1,x
        cmp #$80
        ror push_x+1,x
        ror push_x,x
        rts
.endproc

; void arms_tick(void): after the flight step
.proc arms_tick
        lda lighter
        beq :+
        jsr weigh
:       ldx #1
@cool:  lda cool,x
        beq :+
        bmi :+
        sec
        sbc #6
        sta cool,x
:       dex
        bpl @cool
        lda #0
        sta drop
        sta armed
        lda _fl_ground
        bne @age
        lda _ar_wings
        bne :+
        lda _ar_centre
        eor #NONE
:       sta armed
@age:   ldx tap_age
        inx
        beq :+
        stx tap_age
:       ldy _in_presses
        beq @space
@press: lda armed
        beq @single
        lda tap_age
        cmp #TAP_TICKS+1
        bcs @single
        lda #1                  ; the second press: no guns, even if held
        sta drop
        sta no_guns
        lda #255
        bne :+
@single: lda #0
        sta no_guns
:       sta tap_age
        dey
        bne @press
@space: lda _in_keys
        and #KEY_SPACE
        beq :+
        ldx held_space
        bne :+
        ldx armed
        beq :+
        stx drop
:       sta held_space
        lda _fl_ground
        bne @out
        lda no_guns
        bne @bombs
        lda _in_bits
        and #IN_FIRE
        ora _in_presses
        beq @bombs
        ldx #0
        jsr fire
        ldx #1
        lda gun+1
        cmp #NONE
        beq @bombs
        jsr fire
@bombs: lda drop
        beq @out
        jmp release
@out:   rts
.endproc
