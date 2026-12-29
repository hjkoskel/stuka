;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; flight.s -- the flight model (flight64.h). Reference: host/flight_host.c,
; host/ground_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _flight_accel, _flight_forces, _flight_move, _flight_contacts
        .export _fl_friction, _c_wheel, _c_tail, _c_other, _c_nose
        .export _flight_step, _flight_load, _flight_on_ground, _flight_flip
        .export _flight_heading, _flight_alt, _flight_dive
        .export _fd, _fl_x, _fl_xf, _fl_y, _fl_yf, _fl_ang, _fl_spd8, _fl_speed
        .export _fl_vx, _fl_vy, _fl_ud, _fl_brakes, _fl_mass, _fl_thrust_k
        .export _fl_throttle, _fl_fuel, _fl_extra, _fl_power, _fl_turn, _fl_g
        .export _fl_blackout, _fl_ground, _fl_stalled, _fl_roll
        .import _map_top
        .import _rate_limit, _world_w, _band_y, _ground_y, _ground_type, _ground_slope
        .import divide, _div_frac
        .import _contact_x, _contact_y
        .import _mul16_8, _div_small, _m_sin, _m_cos, _ground_hit_at
        .importzp _m_a, _m_b, _m_ang, _g_x, _g_y

; PlaneData (tables.h)
D_THRUST_K  = 14
D_VPROP     = 16
D_MASS      = 18
D_CD4       = 20
D_CD_BRAKE4 = 22
D_TURN      = 24
D_VSTALL    = 26
D_FUEL      = 30
D_GROUND_ATT = 34
D_ATT_K     = 36
D_SIZE      = 51

GEAR_H      = 4                 ; flight64.h
LANDED      = 1
TOOKOFF     = 2
CRASH       = 4
WATER       = 8
EDGE        = 16
STALLED     = 32
SURF_WATER  = 3                 ; ground.h

DEG7        = 1274              ; 65536 per circle
DEG8        = 1456
DEG18       = 3276
DEG215      = 39139
DEG325      = 59164

.segment "ZPVARS": zeropage
d:      .res 2
t:      .res 2
u:      .res 2
negate: .res 1
head:   .res 1

.segment "DATA"                 ; loaded with the aircraft (disk.s)
_fd:    .res D_SIZE
        .assert D_SIZE = 51, error, "disk.s: FD_SIZE"

.segment "BSS"
_fl_friction: .res 2
_c_wheel: .res 1                ; in the order of the CP_ points
_c_tail:  .res 1
_c_nose:  .res 1
c_rest:   .res 3
_c_other: .res 1
_fl_x:  .res 2
_fl_y:  .res 2
_fl_ang: .res 2
_fl_fuel: .res 2
_fl_power: .res 2
_fl_turn: .res 2
_fl_g:  .res 2
_fl_mass: .res 2
_fl_thrust_k: .res 2
turn_k: .res 2
zeroed:                         ; at the start
_fl_vx: .res 2
_fl_vy: .res 2
_fl_xf: .res 1
_fl_yf: .res 1
_fl_spd8: .res 2
_fl_speed: .res 2
_fl_throttle: .res 2
_fl_extra: .res 2
_fl_blackout: .res 2
_fl_ud: .res 1
_fl_brakes: .res 1
_fl_ground: .res 1
_fl_stalled: .res 1
_fl_roll: .res 1
fuel_acc: .res 1
ZEROED  = * - zeroed
pitch:  .res 1                  ; 1 pull, $FF push
wheel:  .res 1                  ; the brake
events: .res 1
rate:   .res 2
delta:  .res 2

.segment "CODE"

; s16 __fastcall__ flight_accel(s16 delta)
.proc _flight_accel
        sta d
        stx d+1
        lda #0                  ; thrust: fades with speed
        sta t
        sta t+1
        lda _fl_thrust_k
        sta _m_a
        ora _fl_thrust_k+1
        beq @drag
        lda _fl_thrust_k+1
        sta _m_a+1
        lda _fd+D_VPROP
        sec
        sbc _fl_speed
        sta _m_b
        lda _fd+D_VPROP+1
        sbc _fl_speed+1
        sta _m_b+1
        bcc @drag
        jsr _mul16_8
        sta t
        stx t+1
@drag:  lda _fl_speed+1
        lsr a
        sta _m_a+1
        sta _m_b+1
        lda _fl_speed
        ror a
        sta _m_a
        sta _m_b
        jsr _mul16_8
        sta _m_a
        stx _m_a+1
        lda _fd+D_CD4
        ldx _fd+D_CD4+1
        ldy _fl_brakes
        beq :+
        clc
        adc _fd+D_CD_BRAKE4
        tay
        txa
        adc _fd+D_CD_BRAKE4+1
        tax
        tya
:       sta _m_b
        stx _m_b+1
        jsr _mul16_8
        clc
        adc _fl_friction
        sta u
        txa
        adc _fl_friction+1
        sta u+1
        ldy #0                  ; |thrust - drag| / mass
        lda t
        sec
        sbc u
        sta _m_a
        lda t+1
        sbc u+1
        sta _m_a+1
        bcs :+
        lda u
        sec
        sbc t
        sta _m_a
        lda u+1
        sbc t+1
        sta _m_a+1
        iny
:       sty negate
        lda _fl_mass
        sta _m_b
        lda _fl_mass+1
        sta _m_b+1
        jsr _div_small
        ldy negate
        bne @minus
        clc
        adc d
        sta d
        bcc @scale
        inc d+1
        bne @scale              ; or it wrapped to 0: the same code
        beq @scale
@minus: sta t
        lda d
        sec
        sbc t
        sta d
        bcs @scale
        dec d+1

@scale: lda d                   ; u = 2d
        asl a
        sta u
        lda d+1
        rol a
        sta u+1
        lda u                   ; t = 3d
        clc
        adc d
        sta t
        lda u+1
        adc d+1
        sta t+1
        .repeat 3               ; u = 8d, 16d
        asl u
        rol u+1
        .endrepeat
        lda u                   ; (19d + 16) >> 5
        clc
        adc t
        sta t
        lda u+1
        adc t+1
        sta t+1
        lda t
        clc
        adc #16
        sta t
        bcc :+
        inc t+1
:       ldx #0                  ; that is << 3 and one byte down
        lda t+1
        bpl :+
        dex
:       stx negate
        .repeat 3
        asl t
        rol a
        rol negate
        .endrepeat
        sta t
        lda negate
        sta t+1
        lda u+1                 ; 16d -> 8d
        cmp #$80
        ror u+1
        ror u
        lda u                   ; 9d + t
        clc
        adc d
        tay
        lda u+1
        adc d+1
        tax
        tya
        clc
        adc t
        tay
        txa
        adc t+1
        tax
        tya
        rts
.endproc

; void flight_move(void): position + velocity, 1/256 px
.proc _flight_move
        ldx #0
        clc
        lda _fl_xf
        adc _fl_vx
        sta _fl_xf
        lda _fl_vx+1
        bpl :+
        dex
:       adc _fl_x
        sta _fl_x
        txa
        adc _fl_x+1
        sta _fl_x+1
        ldx #0
        clc
        lda _fl_yf
        adc _fl_vy
        sta _fl_yf
        lda _fl_vy+1
        bpl :+
        dex
:       adc _fl_y
        sta _fl_y
        txa
        adc _fl_y+1
        sta _fl_y+1
        rts
.endproc

; void __fastcall__ flight_forces(s16 delta)
.proc _flight_forces
        sta d
        stx d+1
        lda _fl_ang
        sta _m_ang
        lda _fl_ang+1
        sta _m_ang+1
        lda #0                  ; gravity along the path: 60 * sin
        sta _m_a
        lda #60
        sta _m_a+1
        jsr _m_sin              ; X = the high byte
        stx t
        lda #0
        cpx #$80
        bcc :+
        lda #$FF
:       sta t+1
        lda d
        sec
        sbc t
        tay
        lda d+1
        sbc t+1
        tax
        tya
        jsr _flight_accel       ; AX = change of speed * 8
        cpx #$80
        bcs @slower
        adc _fl_spd8
        sta _fl_spd8
        txa
        adc _fl_spd8+1
        sta _fl_spd8+1
        jmp @speed
@slower:
        clc
        adc _fl_spd8
        tay
        txa
        adc _fl_spd8+1
        bcs @store              ; still forward
        tax                     ; a tail slide: -(sum), turned around
        tya
        eor #$FF
        clc
        adc #1
        tay
        lda _fl_ang+1
        eor #$80
        sta _fl_ang+1
        lda _fl_ud
        eor #1
        sta _fl_ud
        txa
        eor #$FF
        cpy #1                  ; carry unless the low byte is 0
        bcs @store
        clc
        adc #1
@store: sta _fl_spd8+1
        sty _fl_spd8
@speed: jsr newspeed
        jsr pixels
        sta _m_a
        stx _m_a+1
        lda _fl_ang
        sta _m_ang
        lda _fl_ang+1
        sta _m_ang+1
        jsr _m_cos
        sta _fl_vx
        stx _fl_vx+1
        jsr _m_sin
        stx t
        eor #$FF
        clc
        adc #1
        sta _fl_vy
        lda t
        eor #$FF
        adc #0
        sta _fl_vy+1

        lda _fd+D_VSTALL        ; too slow: it sinks
        clc
        adc #<350
        tay
        lda _fd+D_VSTALL+1
        adc #>350
        tax
        tya
        sec
        sbc _fl_speed
        sta _m_a
        txa
        sbc _fl_speed+1
        sta _m_a+1
        bcc @fast
        lda #38
        jsr mul8
        clc
        adc _fl_vy
        sta _fl_vy
        txa
        adc _fl_vy+1
        sta _fl_vy+1
@fast:  jmp _flight_move
.endproc

; void flight_contacts(void)
REACH   = 10                    ; of the points (tools/gentables.py)
.proc _flight_contacts
        lda _fl_y               ; its lowest place, from the band's top
        clc
        adc #REACH
        tay
        lda _fl_y+1
        adc #0
        tax
        tya
        sec
        sbc _band_y
        tay
        txa
        sbc _band_y+1
        bmi @clear
        bne @points
        tya
        lsr a
        lsr a
        lsr a
        sta d
        lda _fl_x               ; above all that is near? (ground.s)
        sec
        sbc #REACH
        lda _fl_x+1
        sbc #0
        jsr @above
        bcs @points
        lda _fl_x
        adc #REACH
        lda _fl_x+1
        adc #0
        jsr @above
        bcs @points
@clear: lda #0
        ldx #6                  ; six points and _c_other
:       sta _c_wheel,x
        dex
        bpl :-
        rts

@above: tax                     ; carry clear: yes, in these 256 px
        cpx _world_w+1
        bcs :+
        lda d
        cmp _map_top,x
:       rts

@points:
        lda _fl_ang             ; the heading: 32 steps, rounded
        clc
        lda _fl_ang+1
        adc #4
        lsr a
        lsr a
        lsr a
        ldy _fl_ud
        beq :+
        eor #$1F                ; inverted: (32 - heading) & 31
        clc
        adc #1
        and #$1F
:       sta head                ; point * 32 + heading
        lda #0
        sta t                   ; the point
@point: ldx head
        ldy #0
        lda _contact_x,x
        bpl :+
        dey
:       clc
        adc _fl_x
        sta _g_x
        tya
        adc _fl_x+1
        sta _g_x+1
        lda _contact_y,x
        ldy _fl_ud
        beq :+
        eor #$FF
        clc
        adc #1
:       ldy #0
        cmp #$80
        bcc :+
        dey
:       clc
        adc _fl_y
        sta _g_y
        tya
        adc _fl_y+1
        sta _g_y+1
        jsr _ground_hit_at
        ldx t
        sta _c_wheel,x
        lda head
        clc
        adc #32
        sta head
        inx
        stx t
        cpx #6
        bne @point
        lda _c_nose
        ora c_rest
        ora c_rest+1
        ora c_rest+2
        sta _c_other
        rts
.endproc

; m_a * A >> 8
.proc mul8
        sta _m_b
        lda #0
        sta _m_b+1
        jmp _mul16_8
.endproc

; fl_speed from fl_spd8
.proc newspeed
        lda _fl_spd8+1
        sta _fl_speed+1
        lda _fl_spd8
        lsr _fl_speed+1
        ror a
        lsr _fl_speed+1
        ror a
        lsr _fl_speed+1
        ror a
        sta _fl_speed
        rts
.endproc

; AX = the speed in 1/256 px per tick: / 4 * 6/5
.proc pixels
        lda _fl_speed
        sta _m_a
        lda _fl_speed+1
        sta _m_a+1
        lda #77
        bne mul8
.endproc

; AX = $8000 - AX when it flies belly up
.proc fold
        ldy _fl_ud
        beq out
always: eor #$FF
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #$80
        tax
        tya
out:    rts
.endproc

; the angle of an attitude AX
.proc attitude
        jsr fold
        sta _fl_ang
        stx _fl_ang+1
        rts
.endproc

.proc turnover                  ; belly up or down
        lda _fl_ud
        eor #1
        sta _fl_ud
        rts
.endproc

; void flight_load(void)
.proc _flight_load
        lda _fl_fuel+1          ; fuel / 8 / 125
        sta _m_a+1
        lda _fl_fuel
        ldx #3
:       lsr _m_a+1
        ror a
        dex
        bne :-
        sta _m_a
        lda #125
        jsr divide
        lda _fd+D_MASS
        clc
        adc _m_a
        tay
        lda _fd+D_MASS+1
        adc _m_a+1
        tax
        tya
        clc
        adc _fl_extra
        sta _fl_mass
        txa
        adc _fl_extra+1
        sta _fl_mass+1

        ldy #1                  ; thrust * throttle * engine
:       lda _fd+D_THRUST_K,y
        sta _m_a,y
        lda _fl_throttle,y
        sta _m_b,y
        dey
        bpl :-
        jsr _mul16_8
        sta _m_a
        stx _m_a+1
        ldy #1
:       lda _fl_power,y
        sta _m_b,y
        dey
        bpl :-
        jsr _mul16_8
        ldy _fl_fuel
        bne :+
        ldy _fl_fuel+1
        bne :+
        lda #0
        tax
:       sta _fl_thrust_k
        stx _fl_thrust_k+1

        lda _fd+D_MASS          ; turn * the empty mass / the mass
        clc
        adc #150
        sta _m_a
        lda _fd+D_MASS+1
        adc #0
        sta _m_a+1
        lda _fl_mass
        clc
        adc #150
        sta _m_b
        lda _fl_mass+1
        adc #0
        sta _m_b+1
        jsr _div_frac
        sta _m_a
        stx _m_a+1
        ldy #1
:       lda _fd+D_TURN,y
        sta _m_b,y
        dey
        bpl :-
        jsr _mul16_8
        sta _m_a
        stx _m_a+1
        ldy #1
:       lda _fl_turn,y
        sta _m_b,y
        dey
        bpl :-
        jsr _mul16_8
        sta turn_k
        stx turn_k+1
        rts
.endproc

; void flight_on_ground(s16 x, u8 left): AX, Y
.proc _flight_on_ground
        sta _fl_x
        stx _fl_x+1
        tya
        pha
        ldx #ZEROED-1
        lda #0
:       sta zeroed,x
        dex
        bpl :-
        sta _fl_power           ; 256
        sta _fl_turn
        sta _fl_g
        ldx #1
        stx _fl_power+1
        stx _fl_turn+1
        stx _fl_g+1
        stx _fl_ground
:       lda _fd+D_FUEL,x
        sta _fl_fuel,x
        dex
        bpl :-
        pla
        sta _fl_ud
        jsr settle
        jsr standing
        jmp _flight_load
.endproc

; on its wheels
.proc settle
        lda _fl_x
        ldx _fl_x+1
        jsr _ground_y
        sec
        sbc #GEAR_H
        sta _fl_y
        txa
        sbc #0
        sta _fl_y+1
        lda #0
        sta _fl_yf
        rts
.endproc

.proc standing
        lda _fd+D_GROUND_ATT
        ldx _fd+D_GROUND_ATT+1
        jmp attitude
.endproc

.proc stop
        lda #0
        sta _fl_spd8
        sta _fl_spd8+1
        sta _fl_speed
        sta _fl_speed+1
        rts
.endproc

; void flight_flip(void)
.proc _flight_flip
        lda _fl_ground
        beq air
        lda _fl_speed+1
        bne out
        lda _fl_speed
        cmp #60
        bcs out
        jsr turnover
        jsr standing
        jmp stop
air:    lda _fl_roll
        bne out
        lda #7
        sta _fl_roll
        jmp turnover
out:    rts
.endproc

; u8 flight_heading(void)
.proc _flight_heading
        lda _fl_ang+1
        clc
        adc #4
        lsr a
        lsr a
        lsr a
        ldx #0
        rts
.endproc

; s16 flight_alt(void)
.proc _flight_alt
        lda _fl_x
        ldx _fl_x+1
        jsr _ground_y
        sec
        sbc _fl_y
        tay
        txa
        sbc _fl_y+1
        tax
        tya
        rts
.endproc

; s8 flight_dive(void)
.proc _flight_dive
        lda _fl_ang+1
        tax
        clc
        adc #$40                ; the left half is folded over
        asl a
        lda _fl_ang
        bcc :+
        jsr fold::always
:       stx t+1                 ; / 32 * 45
        ldx #5
:       ldy t+1
        cpy #$80
        ror t+1
        ror a
        dex
        bne :-
        sta t
        ldy t+1
        sty u+1
        jsr times4              ; * 5
        clc
        adc t
        sta t
        lda u+1
        adc t+1
        sta t+1
        sta u+1
        lda t
        asl a
        rol u+1
        jsr times4              ; * 9
        clc
        adc t
        sta t
        lda u+1
        adc t+1
        sta t+1
        lda #128                ; rounded, with the other sign
        sec
        sbc t
        lda #0
        sbc t+1
        ldx #0
        cmp #$80
        bcc :+
        dex
:       rts
times4: asl a
        rol u+1
        asl a
        rol u+1
        rts
.endproc

.proc burn_fuel
        lda _fl_fuel
        ora _fl_fuel+1
        beq out
        lda _fl_throttle+1      ; 1 + throttle / 64
        lsr a
        lda _fl_throttle
        ror a
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a
        clc
        adc #1
        sta t
        adc fuel_acc
        cmp #5
        bcc :+
        inc t
        sbc #5
:       sta fuel_acc
        lda _fl_fuel
        sec
        sbc t
        tay
        lda _fl_fuel+1
        sbc #0
        bcc empty
        sta _fl_fuel+1
        sty _fl_fuel
        ora _fl_fuel
        bne out
empty:  lda #0
        sta _fl_fuel
        sta _fl_fuel+1
        jmp _flight_load
out:    rts
.endproc

; A = events. fl_spd8 and what follows from it, on wheels
.proc ground_step
        lda _fl_mass+1          ; rolling: mass * 2
        sta _fl_friction+1
        lda _fl_mass
        asl a
        rol _fl_friction+1
        sta _fl_friction
        lda wheel
        beq :++
        lda _fl_mass+1          ; brakes: * 16 more
        sta t+1
        lda _fl_mass
        ldx #4
:       asl a
        rol t+1
        dex
        bne :-
        clc
        adc _fl_friction
        sta _fl_friction
        lda t+1
        adc _fl_friction+1
        sta _fl_friction+1
:       lda #0
        tax
        jsr _flight_accel
        cpx #$80
        php
        clc
        adc _fl_spd8
        sta _fl_spd8
        txa
        adc _fl_spd8+1
        sta _fl_spd8+1
        bcs @moves
        plp
        bcc @rolls
        jsr stop                ; it would roll backward
        clc
        bcc @rolls
@moves: plp
@rolls: jsr newspeed
        jsr burn_fuel

        lda _fd+D_VSTALL        ; m_a = the rotation speed - the speed
        clc
        adc #120
        tay
        lda _fd+D_VSTALL+1
        adc #0
        tax
        tya
        sec
        sbc _fl_speed
        sta _m_a
        txa
        sbc _fl_speed+1
        sta _m_a+1
        bcc fast
        ora _m_a
        bne slow
fast:   lda pitch               ; as fast or faster
        beq level
        bmi level
        lda #0
        sta _fl_ground
        lda #<DEG7
        ldx #>DEG7
        jsr attitude
        lda _fl_y
        sec
        sbc #2
        sta _fl_y
        bcs :+
        dec _fl_y+1
:       lda #TOOKOFF
        rts
level:  lda #0
        tax
        beq lifted
slow:   ldy #1                  ; the tail comes up with speed
:       lda _fd+D_ATT_K,y
        sta _m_b,y
        dey
        bpl :-
        jsr _mul16_8
lifted: jsr attitude

        jsr pixels
        ldy _fl_ud
        beq :+
        jsr negated
:       sta _fl_vx
        stx _fl_vx+1
        lda #0
        sta _fl_vy
        sta _fl_vy+1
        jsr _flight_move
        lda _fl_x+1             ; the edges of the world
        bmi left
        bne :+
        lda _fl_x
        cmp #8
        bcs :+
left:   lda #8
        ldx #0
        beq edge
:       lda _world_w
        sec
        sbc #8
        tay
        lda _world_w+1
        sbc #0
        tax
        cpy _fl_x
        sbc _fl_x+1
        bcs inside
        tya
edge:   sta _fl_x
        stx _fl_x+1
        jsr stop
inside: jsr settle
        lda _fl_x
        ldx _fl_x+1
        jsr _ground_type
        cmp #SURF_WATER
        bne :+
        lda #CRASH|WATER
        rts
:       lda #<500               ; a steep bank
        cmp _fl_speed
        lda #>500
        sbc _fl_speed+1
        bcs :+
        lda #5
        jsr steep
        bcs hurt
:       lda _fl_speed
        ora _fl_speed+1
        beq fine
        jsr _flight_contacts
        lda _c_nose
        bne hurt
fine:   lda #0
        rts
hurt:   lda #CRASH
        rts
.endproc

.proc negated                   ; AX = -AX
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

; carry set: the ground rises or falls by A px or more
.proc steep
        pha
        lda _fl_x
        ldx _fl_x+1
        jsr _ground_slope
        cmp #$80
        bcc :+
        eor #$FF
        adc #0
:       sta t
        pla
        sta u
        lda t
        cmp u
        rts
.endproc

; carry set: slow, level and on good ground
.proc landing_ok
        lda _fl_x
        ldx _fl_x+1
        jsr _ground_type
        cmp #SURF_WATER
        beq no
        lda #<2700
        cmp _fl_speed
        lda #>2700
        sbc _fl_speed+1
        bcc no
        lda #<614
        cmp _fl_vy
        lda #>614
        sbc _fl_vy+1
        bvc :+
        eor #$80
:       bmi no
        lda #4
        jsr steep
        bcs no
        lda _fl_ang
        ldx _fl_ang+1
        jsr fold                ; -8 to 18 degrees
        clc
        adc #<(DEG8-1)
        tay
        txa
        adc #>(DEG8-1)
        tax
        lda #<(DEG18+DEG8-2)
        sty t
        cmp t
        stx t
        lda #>(DEG18+DEG8-2)
        sbc t
        rts                     ; carry set: not more
no:     clc
        rts
.endproc

; A = events: what touches the ground
.proc touch
        jsr _flight_contacts
        lda _c_wheel
        ora _c_tail
        ora _c_other
        bne :+
        rts
:       and #2
        beq :+
        lda #WATER
:       ora #CRASH
        pha
        lda _c_other
        bne crash
        lda _c_wheel
        beq tail
        cmp #1
        bne crash
        jsr landing_ok
        bcc crash
        lda #1
        sta _fl_ground
        lda #0
        sta _fl_stalled
        sta _fl_brakes
        lda _fl_spd8+1          ; a quarter of it is gone
        sta t+1
        lda _fl_spd8
        lsr t+1
        ror a
        lsr t+1
        ror a
        sta t
        lda _fl_spd8
        sec
        sbc t
        sta _fl_spd8
        lda _fl_spd8+1
        sbc t+1
        sta _fl_spd8+1
        jsr newspeed
        jsr settle
        pla
        lda #LANDED
        rts
tail:   lda _c_tail             ; the tail wheel first: it settles
        cmp #1
        bne crash
        lda _fl_vy
        cmp #<154
        lda _fl_vy+1
        sbc #>154
        bvc :+
        eor #$80
:       bpl crash
        jsr landing_ok
        bcc crash
        lda _fl_y
        bne :+
        dec _fl_y+1
:       dec _fl_y
        pla
        lda #0
        rts
crash:  pla
        rts
.endproc

; carry set: fl_y is less than 12
.proc high
        lda _fl_y
        cmp #12
        lda _fl_y+1
        sbc #0
        bvc :+
        eor #$80
:       asl a
        rts
.endproc

; carry clear: slower than the stalling speed + A
.proc stalling
        clc
        adc _fd+D_VSTALL
        sta t
        lda _fd+D_VSTALL+1
        adc #0
        sta t+1
        lda _fl_speed
        cmp t
        lda _fl_speed+1
        sbc t+1
        rts
.endproc

; blackout -= A, not below 0
.proc recover
        sta t
        lda _fl_blackout
        sec
        sbc t
        tay
        lda _fl_blackout+1
        sbc #0
        bcs :+
        lda #0
        tay
:       sty _fl_blackout
        sta _fl_blackout+1
        rts
.endproc

; u8 flight_step(s8 pitch, u8 wheel_brake): X, A
.proc _flight_step
        sta wheel
        stx pitch
        lda _fl_roll
        beq :+
        dec _fl_roll
:       lda _fl_ground
        beq air
        lda #0
        sta _fl_g
        lda #1
        sta _fl_g+1
        lda #7
        jsr recover
        jsr ground_step
        ldx #0
        rts

        ; ---- controls and the g load the pilot feels
air:    lda #0
        sta events
        sta delta
        sta delta+1
        sta _m_a
        lda #1
        sta _m_a+1
        lda _fl_ang
        sta _m_ang
        lda _fl_ang+1
        sta _m_ang+1
        jsr _m_cos
        ldy _fl_ud
        beq :+
        jsr negated
:       sta _fl_g
        stx _fl_g+1
        lda pitch
        beq felt
        lda _fl_stalled
        bne felt
        lda #1
        jsr stalling
        bcs turn
felt:   jmp blackout

turn:   lda turn_k
        sta rate
        lda turn_k+1
        sta rate+1
        lda _fl_speed
        sec
        sbc _fd+D_VSTALL
        sta _m_a
        tay
        lda _fl_speed+1
        sbc _fd+D_VSTALL+1
        sta _m_a+1
        cpy #<900
        sbc #>900
        bcs :+
        lda #73                 ; * 256 / 900
        jsr mul8
        sta _m_a
        stx _m_a+1
        lda turn_k
        sta _m_b
        lda turn_k+1
        sta _m_b+1
        jsr _mul16_8
        sta rate
        stx rate+1
:       lda _fl_speed+1         ; 7 g: rate_limit[speed / 64]
        sta t
        lda _fl_speed
        asl a
        rol t
        asl a
        rol t
        lda t
        asl a
        tax
        lda _rate_limit,x
        cmp rate
        lda _rate_limit+1,x
        sbc rate+1
        bcs :+
        lda _rate_limit,x
        sta rate
        lda _rate_limit+1,x
        sta rate+1
:       lda _fl_speed
        sta _m_a
        lda _fl_speed+1
        sta _m_a+1
        lda rate
        sta _m_b
        lda rate+1
        sta _m_b+1
        jsr _mul16_8
        sta _m_a
        stx _m_a+1
        txa                     ; turning bleeds energy: / 512
        lsr a
        beq :+
        eor #$FF
        clc
        adc #1
        sta delta
        dec delta+1
:       lda #130                ; speed * rate / 2009
        jsr mul8
        stx t+1
        lsr t+1
        ror a
        lsr t+1
        ror a
        sta t
        bit pitch
        bmi @push
        clc
        adc _fl_g
        sta _fl_g
        lda t+1
        adc _fl_g+1
        jmp @load
@push:  lda _fl_g
        sec
        sbc t
        sta _fl_g
        lda _fl_g+1
        sbc t+1
@load:  sta _fl_g+1
        lda rate                ; to 65536 per circle, * 6/5
        sta _m_a
        lda rate+1
        sta _m_a+1
        lda #218
        jsr mul8
        sta t
        stx t+1
        lda pitch
        cmp #$80
        lda #0
        rol a                   ; 1: push
        eor _fl_ud
        bne @down               ; push, or pull and belly up
        lda _fl_ang
        clc
        adc t
        sta _fl_ang
        lda _fl_ang+1
        adc t+1
        jmp @ang
@down:  lda _fl_ang
        sec
        sbc t
        sta _fl_ang
        lda _fl_ang+1
        sbc t+1
@ang:   sta _fl_ang+1

        ; ---- blackout: only positive g, above 5
blackout:
        lda _fl_g+1
        bmi @less
        sec
        sbc #5
        bcc @less
        sta t
        ora _fl_g
        beq @less
        lda _fl_g               ; += (g - 5) / 64 + 1, up to 256
        asl a
        rol t
        asl a
        rol t
        lda t
        sec
        adc _fl_blackout
        sta _fl_blackout
        bcc :+
        inc _fl_blackout+1
:       lda _fl_blackout+1
        beq stall
        lda #0
        sta _fl_blackout
        lda #1
        sta _fl_blackout+1
        bne stall
@less:  lda #6
        jsr recover

        ; ---- stall: the nose falls to a moderate dive until speed returns
stall:  lda _fl_stalled
        bne stalled
        lda #0
        jsr stalling
        bcc @now
        jsr high
        jcc flies
@now:   lda #1
        sta _fl_stalled
        lda #STALLED
        sta events
stalled: jsr _flight_dive
        sec
        sbc #35
        bvc :+
        eor #$80
:       bpl steepen
        lda _fl_ang+1           ; t = where it turns to, u = how far
        clc
        adc #$40
        asl a
        lda #<DEG325
        ldx #>DEG325
        bcc :+
        lda #<DEG215
        ldx #>DEG215
:       sta t
        stx t+1
        sec
        sbc _fl_ang
        tay
        txa
        sbc _fl_ang+1
        tax
        tya                     ; -655 to 655: there
        clc
        adc #<655
        tay
        txa
        adc #>655
        cpy #<1311
        sbc #>1311
        bcs @far
        lda t
        sta _fl_ang
        lda t+1
        jmp @turned
@far:   txa
        bmi @minus
        lda _fl_ang             ; 3 degrees per PC tick
        clc
        adc #<656
        sta _fl_ang
        lda _fl_ang+1
        adc #>656
        jmp @turned
@minus: lda _fl_ang
        sec
        sbc #<656
        sta _fl_ang
        lda _fl_ang+1
        sbc #>656
@turned: sta _fl_ang+1
steepen: lda #251
        jsr stalling
        bcc flies
        jsr high
        bcs flies
        lda #0
        sta _fl_stalled

flies:  lda #0
        sta _fl_friction
        sta _fl_friction+1
        lda delta
        ldx delta+1
        jsr _flight_forces
        jsr burn_fuel

        ; ---- the edges of the world turn it back
        lda _fl_vx+1
        bmi @left
        ora _fl_vx
        beq @inside
        lda _world_w
        sec
        sbc #40
        tay
        lda _world_w+1
        sbc #0
        cpy _fl_x
        sbc _fl_x+1
        bcs @inside
        bcc @back
@left:  lda _fl_x+1
        bmi @back
        bne @inside
        lda _fl_x
        cmp #40
        bcs @inside
@back:  lda _fl_ang
        ldx _fl_ang+1
        jsr fold::always
        sta _fl_ang
        stx _fl_ang+1
        jsr turnover
        lda #7
        sta _fl_roll
        lda events
        ora #EDGE
        sta events
@inside:
        lda _fl_y+1
        bpl :+
        lda #0
        sta _fl_y
        sta _fl_y+1
:       lda _band_y             ; near the ground?
        sec
        sbc #12
        tay
        lda _band_y+1
        sbc #0
        cpy _fl_y
        sbc _fl_y+1
        bcs :+
        jsr touch
        ora events
        sta events
:       lda events
        ldx #0
        rts
.endproc
