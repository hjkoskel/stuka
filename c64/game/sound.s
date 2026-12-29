;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; sound.s -- the engine, the siren, the whistle, the horn (sound64.h).
; Reference: host/sound_host.c

        .setcpu "6502"
        .export _sound_start, _sound_tick, _sound_off, _snd_wail
        .import _snd_engine, _snd_siren, _snd_fall, _snd_horn, _snd_new
        .import _fl_throttle, _fl_fuel, _fl_power, _fl_ground, _fl_speed, _fd
        .import _pl_dead, _pl_dive, _pl_warn, _pr_type, _pr_age, _g_tick, umul8
        .importzp plo

D_SIREN = 38                    ; PlaneData (tables.h)
BOMB    = 2                     ; weapons64.h
WARN_PULLUP = $01               ; player64.h
WARN_STALL  = $04

        .assert _snd_siren = _snd_engine+2, lderror, "in this order"
        .assert _snd_fall = _snd_engine+4, lderror, "in this order"
        .assert _snd_horn = _snd_engine+6, lderror, "in this order"

.segment "BSS"
revs:   .res 2
_snd_wail: .res 2
want:   .res 2
t:      .res 2

.segment "START"
; void sound_start(void)
.proc _sound_start
        lda #<1120
        sta revs
        lda #>1120
        sta revs+1
        lda #0
        sta _snd_wail
        sta _snd_wail+1
        jmp _sound_off
.endproc

.segment "CODE"
; void sound_off(void)
.proc _sound_off
        ldx #7
        lda #0
:       sta _snd_engine,x
        dex
        bpl :-
        lda #1
        sta _snd_new
        rts
.endproc

; void sound_tick(void): every other tick
.proc _sound_tick
        lda #0
        sta _snd_new
        ; a constant-speed propeller: 66 Hz idling, 103 Hz at full throttle
        lda _fl_throttle+1      ; 1120 + throttle * 5 / 2
        sta t+1
        lda _fl_throttle
        asl a
        rol t+1
        asl a
        rol t+1
        adc _fl_throttle
        sta t
        lda t+1
        adc _fl_throttle+1
        lsr a
        ror t
        tax
        lda t
        clc
        adc #<1120
        sta t
        txa
        adc #>1120
        sta t+1
        lda t                   ; a quarter of the way, and 1
        sec
        sbc revs
        tay
        lda t+1
        sbc revs+1
        bcc @down
        bne @up
        cpy #0
        beq @steady
@up:    jsr quarter
        sec
        lda revs
        adc t
        sta revs
        lda revs+1
        adc t+1
        sta revs+1
        jmp @steady
@down:  tax
        tya
        eor #$FF
        clc
        adc #1
        tay
        txa
        eor #$FF
        adc #0
        jsr quarter
        clc
        lda revs
        sbc t
        sta revs
        lda revs+1
        sbc t+1
        sta revs+1
@steady:
        ldx #0
        ldy #0
        lda _pl_dead
        bne @engine
        lda _fl_fuel
        ora _fl_fuel+1
        beq @engine
        lda _fl_power
        ora _fl_power+1
        beq @engine
        ldx revs
        ldy revs+1
@engine: stx _snd_engine
        sty _snd_engine+1

        lda #0                  ; the siren
        sta want
        sta want+1
        lda _fd+D_SIREN
        beq @wail
        lda _fl_ground
        ora _pl_dead
        bne @wail
        lda _pl_dive
        bmi @wail
        cmp #26
        bcc @wail
        lda _fl_speed
        sec
        sbc #<2200
        sta want
        lda _fl_speed+1
        sbc #>2200
        sta want+1
        bcs :+
        lda #0
        sta want
        sta want+1
        beq @wail
:       lda #<1536
        cmp want
        lda #>1536
        sbc want+1
        bcs :+
        lda #0
        sta want
        lda #>2048
        sta want+1
        bne @wail
:       ldy want                ; * 21 / 16, which is almost 8 / 6
        lda want+1
        jsr quarter
        jsr add
        jsr quarter1
        jsr add
@wail:  lsr _snd_wail+1         ; it follows slowly
        ror _snd_wail
        lsr want+1
        ror want
        lda _snd_wail
        clc
        adc want
        sta _snd_wail
        tax
        lda _snd_wail+1
        adc want+1
        sta _snd_wail+1
        bne @wails
        cpx #241
        bcs @wails
        lda #0                  ; the PC's 330 Hz times (150 + siren * 3 / 4)
        tax                     ; / 256
        beq @siren
@wails: stx t                   ; 3293 + 2 1/16 * wail
        stx want
        sta want+1
        ldy #4
:       lsr a
        ror t
        dey
        bne :-
        sta t+1
        asl want
        rol want+1
        lda t
        clc
        adc want
        tax
        lda t+1
        adc want+1
        tay
        txa
        clc
        adc #<3293
        tax
        tya
        adc #>3293
@siren: stx _snd_siren
        sta _snd_siren+1

        ldx #0                  ; the whistle: of the youngest bomb
        stx want
        lda #$FF
        ldx #31
@bomb:  ldy _pr_type,x
        cpy #BOMB
        bne :+
        ldy _pr_age,x
        cpy #8
        bcc :+
        cmp _pr_age,x
        bcc :+
        tya
        inc want                ; there is one
:       dex
        cpx #26
        bcs @bomb
        ldx want
        beq @silent
        cmp #81
        bcs @long
        ldy #160                ; 21500 - 160 * its age
        jsr umul8
        sta t+1
        lda #<21500
        sec
        sbc plo
        tax
        lda #>21500
        sbc t+1
        bne @fall
@long:  ldx #<8800
        lda #>8800
        bne @fall
@silent: lda #0
        tax
@fall:  stx _snd_fall
        sta _snd_fall+1

        ldx #0                  ; the horn
        ldy #0
        lda _pl_dead
        bne @horn
        lda _pl_warn
        lsr a
        bcs @pull
        and #WARN_STALL/2
        beq @horn
        lda _g_tick
        and #8
        beq @horn
        ldx #<5300
        ldy #>5300
        bne @horn
@pull:  lda _g_tick
        and #4
        beq @horn
        ldx #<7150
        ldy #>7150
@horn:  stx _snd_horn
        sty _snd_horn+1
        lda #1
        sta _snd_new
        rts

quarter: sty t                  ; t = A:Y / 4
        sta t+1
quarter1:
        ldy #2
:       lsr t+1
        ror t
        dey
        bne :-
        rts
add:    lda want
        clc
        adc t
        sta want
        lda want+1
        adc t+1
        sta want+1
        rts
.endproc
