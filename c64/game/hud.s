;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; hud.s -- the panel, one field at a time (hud64.h).
; Reference: host/hud_host.c

        .setcpu "6502"
        .export _hud_start, _hud_draw, _hud_line, _hud_message
        .import _hud_at, _hud_value, _hud_digits, _hud_colour, _hud_puts, _hud_num
        .import _strip_start, _strip_draw, _flight_alt
        .import _pl_airframe, _pl_engine, _pl_leak, _pl_warn, _pl_dive
        .import _ar_shown, _ar_rounds, _ar_centre, _ar_wings
        .import _fd, _fl_speed, _fl_ground, _fl_throttle, _fl_fuel, _fl_g
        .import _mul16_8, _div_small, umul8
        .importzp _m_a, _m_b, plo

D_FUEL     = 30                 ; PlaneData (tables.h)
D_AIRFRAME = 32
D_GUN2     = 42
D_WING_N   = 47
ROW0    = 21*40                 ; its first two rows; the high byte is always 3
ROW1    = 22*40
NONE    = 255
MSG_LEN = 20

        .assert _pl_engine = _pl_airframe+1, lderror, "in this order"

.segment "BSS"
msg:    .res 2
msg_new: .res 1
msg_time: .res 1                ; visits: 16 ticks each
field:  .res 1
climb_shown: .res 1
warn_shown: .res 1
worn:   .res 3
icons:  .res 6
load_at: .res 3                 ; columns: rounds, bombs, the second guns' rounds or 0
t:      .res 2

.segment "RODATA"
; fixed texts
T_THR   = 1
T_F     = 2
T_ALT   = 3
T_DIVE  = 4
T_CLIMB = 5
T_G     = 6
T_POINT = 7
T_PLUS  = 8
T_MINUS = 9
t_at:   .byte <(ROW0+1), <(ROW0+26), <(ROW0+33), <(ROW0+9), <(ROW0+18)
        .byte <(ROW0+18), <(ROW1+33), <(ROW1+37), <(ROW1+34), <(ROW1+34)
s_spd:  .asciiz "SPD"
s_thr:  .asciiz "THR"
s_f:    .asciiz "F"
s_alt:  .asciiz "ALT"
s_dive: .asciiz "DIVE"
s_climb: .asciiz "CLMB"
s_g:    .asciiz "G"
s_point: .asciiz "."
s_plus: .asciiz " "
s_minus: .asciiz "-"
t_lo:   .byte <s_spd, <s_thr, <s_f, <s_alt, <s_dive, <s_climb, <s_g, <s_point, <s_plus, <s_minus
t_hi:   .byte >s_spd, >s_thr, >s_f, >s_alt, >s_dive, >s_climb, >s_g, >s_point, >s_plus, >s_minus
; numbers
N_SPEED = 0
N_ALT   = 1
N_DIVE  = 2
N_THR   = 3
N_FUEL  = 4
N_G     = 5
N_TENTH = 6
n_at:   .byte <(ROW0+4), <(ROW0+13), <(ROW0+23), <(ROW0+29), <(ROW0+34)
        .byte <(ROW1+35), <(ROW1+38)
n_len:  .byte 4, 4, 2, 3, 3, 2, 1
; warnings, the most urgent one first
w_bit:  .byte $01, $20, $02, $04, $10, $08
WARNS   = * - w_bit
w_col:  .byte 2, 7, 2, 7, 7, 7, 1
s_pull: .asciiz "PULL UP!"
s_past: .asciiz "PAST VERTICAL"
s_over: .asciiz "OVERSPEED"
s_stall: .asciiz "STALL"
s_brake: .asciiz "BRAKE: PUSH"
s_fuel: .byte "LOW FUEL"
s_none: .byte 0
w_lo:   .byte <s_pull, <s_past, <s_over, <s_stall, <s_brake, <s_fuel, <s_none
w_hi:   .byte >s_pull, >s_past, >s_over, >s_stall, >s_brake, >s_fuel, >s_none
draws:  .word speed-1, height-1, angle-1, throttle-1, load-1, height-1, fuel-1, news-1

.segment "START"
; void hud_start(void)
.proc _hud_start
        ldx #0
        stx worn
        stx worn+1
        stx worn+2
        stx msg_time
        stx field
        stx climb_shown
        stx warn_shown
        ldy #T_ALT
        jsr grey
        ldy #T_DIVE
        jsr grey
        ldy #T_G
        jsr grey
        ldy #T_POINT
        lda #1
        jsr text
        jsr labels
        ldx #2                  ; what the aircraft carries
        lda _fd+D_GUN2
        cmp #NONE
        beq @at
        ldx #5
        lda _fd+D_WING_N
        beq @at
        ldx #8
@at:    ldy #2
:       lda places,x
        sta load_at,y
        dex
        dey
        bpl :-
        ldy load_at+2
        beq @one
        lda #15                 ; the second guns in grey
        sta _hud_colour
        lda #4
        sta _hud_digits
        lda #<s_none
        ldx #>s_none
        jsr puts
@one:   jmp _strip_start
grey:   lda #15
        jmp text
; four digits each: most have one kind of guns, some a second one, and the
; FW 190 F-8 has wing bombs, too, but never more than three digits
places: .byte <(ROW1+22), <(ROW1+27), 0
        .byte <(ROW1+21), <(ROW1+31), <(ROW1+26)
        .byte <(ROW1+20), <(ROW1+28), <(ROW1+24)
.endproc

.segment "CODE"
; void __fastcall__ hud_message(const char *s)
.proc _hud_message
        sta msg
        stx msg+1
        lda #1
        sta msg_new
        rts
.endproc

; void __fastcall__ hud_line(const char *s)
.proc _hud_line
        ldy #1
.endproc                        ; falls through
; the message X:A in colour Y
.proc line
        sty _hud_colour
        ldy #MSG_LEN
        sty _hud_digits
        ldy #<(ROW1+1)
.endproc
.proc puts
        sty _hud_at
        ldy #>ROW1
        sty _hud_at+1
        jmp _hud_puts
.endproc

; text Y in colour A
.proc text
        sta _hud_colour
        lda #0
        sta _hud_digits
        ldx t_hi,y
        lda t_at,y
        pha
        lda t_lo,y
        sta t
        pla
        tay
        lda t
        jmp puts
.endproc

; number Y = X:A
.proc number
        sta _hud_value
        stx _hud_value+1
        lda n_len,y
        sta _hud_digits
        lda n_at,y
.endproc                        ; falls through
.proc number_at
        sta _hud_at
        lda #>ROW1
        sta _hud_at+1
        jmp _hud_num
.endproc

; the labels show the condition: SPD the airframe, THR the engine, F the
; tank; grey, yellow, red
.proc labels
        ldx #1
@next:  lda _fd+D_AIRFRAME,x
        lsr a
        lsr a
        sta t
        lda _fd+D_AIRFRAME,x
        sec
        sbc t
        ldy #15
        cmp _pl_airframe,x      ; more than 3/4
        bcc @set
        lsr t
        lda _fd+D_AIRFRAME,x
        lsr a
        sec
        sbc t
        ldy #7
        cmp _pl_airframe,x      ; 3/8
        bcc @set
        ldy #2
@set:   jsr label
        dex
        bpl @next
        ldx #2
        ldy #15
        lda _pl_leak
        beq label
        ldy #7
        cmp #5
        bcc label
        ldy #2
; label X in colour Y; keeps X
label:  tya
        cmp worn,x
        beq @out
        sta worn,x
        txa
        pha
        tay
        lda worn,x
        jsr text
        pla
        tax
@out:   rts
.endproc

; a message first, then the most urgent warning
.proc text_field
        lda msg_new
        beq @old
        lda #0
        sta msg_new
        sta warn_shown
        lda #5
        sta msg_time
        lda msg
        ldx msg+1
        jmp _hud_line
@old:   lda msg_time
        beq @warn
        dec msg_time
        beq @over
        lda _pl_warn            ; pull up, overspeed, past vertical
        and #$23
        beq @out
        lda #0
        sta msg_time
@over:  lda #$FF
        sta warn_shown
@warn:  lda _pl_warn
        cmp warn_shown
        beq @out
        sta warn_shown
        ldx #0
@find:  lda w_bit,x
        and _pl_warn
        bne @put
        inx
        cpx #WARNS
        bne @find
@put:   ldy w_col,x
        lda w_lo,x
        pha
        lda w_hi,x
        tax
        pla
        jmp line
@out:   rts
.endproc

; void hud_draw(void): one field, every other tick
.proc _hud_draw
        jsr _strip_draw
        inc field
        lda field
        and #7
        sta field
        asl a
        tay
        lda draws+1,y
        pha
        lda draws,y
        pha
        rts
.endproc

; bombs and rounds, drawn when they change; bit 0 of ar_shown: the bombs
; are up to date, bit 1: the rounds. The bombs go first: a gun that fires
; changes the rounds all the time
.proc load
        lda _ar_shown
        cmp #3
        beq speed
        lsr a
        bcc @bombs
        lda #3
        sta _ar_shown
        ldx #2                  ; both: they fire together
@guns:  lda _ar_rounds,x
        sta _hud_value
        lda _ar_rounds+1,x
        sta _hud_value+1
        lda #4
        sta _hud_digits
        stx t
        lda load_at,x
        beq :+
        jsr number_at
:       ldx t
        dex
        dex
        bpl @guns
        rts
@bombs: inc _ar_shown
        ldx _fd+D_WING_N        ; a character for each one it can carry
        inx
        lda #0
        beq @put
@next:  lda #$20
@put:   sta icons,x
        dex
        bpl @next
        ldx _ar_wings
        beq @centre
        lda #$5C                ; character 28: a small bomb
@wing:  sta icons,x
        dex
        bne @wing
@centre:
        lda _ar_centre
        cmp #NONE
        beq :+
        lda #$5B                ; 27: a large one
        sta icons
:       lda #7
        sta _hud_colour
        lda #0
        sta _hud_digits
        lda #<icons
        ldx #>icons
        ldy load_at+1
        jmp puts
.endproc

.proc speed
        lda _fl_speed           ; / 6: km/h
        ldx _fl_speed+1
        ldy #171
        jsr times
        stx t
        lsr t
        ror a
        lsr t
        ror a
        ldx t
        ldy #N_SPEED
        jmp number
.endproc

; X:A = X:A * Y / 256
.proc times
        sta _m_a
        stx _m_a+1
        sty _m_b
        lda #0
        sta _m_b+1
        jmp _mul16_8
.endproc

.proc throttle
        lda _fl_throttle
        ldx _fl_throttle+1
        ldy #100
        jsr times
        ldy #N_THR
        jmp number
.endproc

.proc height
        lda _fl_ground
        bne @zero
        jsr _flight_alt
        cpx #0
        bpl @m
@zero:  lda #0
        tax
@m:     sta t                   ; * 6: m
        stx t+1
        asl a
        rol t+1
        adc t                   ; carry is clear
        sta t
        txa
        adc t+1
        asl t
        rol a
        tax
        lda t
        ldy #N_ALT
        jsr number
        lda field
        cmp #5
        beq g_load
        rts
.endproc

.proc angle
        lda _pl_dive
        asl a
        lda #0
        rol a
        cmp climb_shown
        beq :+
        sta climb_shown
        clc
        adc #T_DIVE
        tay
        lda #15
        jsr text
:       lda _pl_dive
        bpl :+
        eor #$FF
        clc
        adc #1
:       ldx #0
        ldy #N_DIVE
        jsr number
.endproc                        ; falls through
; tenths of a g
.proc g_load
        ldy #T_PLUS
        lda _fl_g
        ldx _fl_g+1
        bpl :+
        ldy #T_MINUS
        eor #$FF
        clc
        adc #1
        pha
        txa
        eor #$FF
        adc #0
        tax
        pla
:       stx t+1                 ; * 10
        sta t
        asl a
        rol t+1
        asl a
        rol t+1
        adc t
        sta t
        txa
        adc t+1
        asl t
        rol a
        sta t+1
        asl t                   ; rounded
        lda t+1
        adc #0
        sta t+1
        lda #1
        jsr text
        lda t+1
        ldx #0
@ten:   cmp #10
        bcc :+
        sbc #10
        inx
        bne @ten
:       sta t+1
        txa
        ldx #0
        ldy #N_G
        jsr number
        lda t+1
        ldx #0
        ldy #N_TENTH
        jmp number
.endproc

.proc fuel                      ; percent
        lda _fl_fuel
        sta _m_a
        lda _fl_fuel+1
        ldx #4
:       lsr a
        ror _m_a
        dex
        bne :-
        ldy #25                 ; * 25
        jsr umul8
        lda plo
        pha
        lda _m_a
        ldy #25
        jsr umul8
        sta _m_a+1
        pla
        clc
        adc _m_a+1
        lsr a                   ; / 4
        ror plo
        lsr a
        ror plo
        sta _m_a+1
        lda plo
        sta _m_a
        lda _fd+D_FUEL+1
        sta _m_b
        lda #0
        sta _m_b+1
        jsr _div_small
        ldx #0
        ldy #N_FUEL
        jmp number
.endproc

.proc news
        jsr text_field
        jmp labels
.endproc
