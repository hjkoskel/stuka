;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; rules.s -- the mission's goals and events (rules.h).
; Reference: host/rules_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _rules_start, _rules_tick, _rules_lost, _rules_go_on
        .export _ms_result, _ms_lost, _ms_goal, _ms_fired, _ms_alarm, _ms_told
        .export _ms_scan, _ms_stop, _ms_kills, _tg_total, _tg_dead
        .import _un_n, _un_flags, _un_xl, _un_xh, _un_yl, _un_yh, _un_w, _ve_n
        .import _g_tick, _pl_dead, _fl_x, _fl_ground, _fl_speed, _news, _fighters_wave
        .importzp ptr1, tmp1, tmp2

MISSION = $A000                 ; mission64.h
OBJECTS = MISSION+60
VEHICLES = MISSION+65
NEVENTS = MISSION+70
NGOALS  = MISSION+71
RETURN  = MISSION+75            ; messages
WON     = MISSION+77
LOST    = MISSION+79
PARTIAL = MISSION+81
GO_TYPE = MISSION+84
GO_TAG  = MISSION+88
GO_COUNT = MISSION+92
GO_X0   = MISSION+96
GO_DONE = MISSION+112
GO_FAIL = MISSION+120
EV_WHEN = MISSION+128
EV_A    = MISSION+144
EV_B    = MISSION+176
EV_WHAT = MISSION+208
EV_ARG  = MISSION+224
HOME_X0 = MISSION+18
HOME_X1 = MISSION+20
SOVIET  = 2
NONE    = 255
STOP    = 1                     ; goals
PROTECT = 2
LAND    = 4

.segment "BSS"
state:                          ; rules_start() clears all of this
_ms_result: .res 1
_ms_lost:   .res 1
_ms_goal:   .res 4
_ms_fired:  .res 16
_ms_alarm:  .res 1
_ms_told:   .res 1
_ms_scan:   .res 1
_ms_kills:  .res 1
_tg_total:  .res 8
_tg_dead:   .res 8
STATE   = * - state
_ms_stop:   .res 1
which:  .res 1
wave:   .res 1

.segment "RODATA"
bit_of: .byte 1, 2, 4, 8, 16, 32, 64, 128

.segment "START"
; void rules_start(void)
.proc _rules_start
        ldx #STATE-1
        lda #0
@clear: sta state,x
        dex
        bpl @clear
        lda #NONE
        sta _ms_stop
        ldx #3
@goal:  cpx NGOALS
        bcs @next
        lda GO_TYPE,x
        cmp #STOP
        bne @next
        stx _ms_stop
@next:  dex
        bpl @goal
        ldx #0
@unit:  cpx _un_n
        beq @done
        lda _un_flags,x
        bpl @dead
        jsr arrived
@dead:  inx
        bne @unit
@done:  rts
.endproc

.segment "CODE"
; ptr1 = the object of unit X
.proc object
        lda #0
        sta ptr1+1
        txa                     ; * 12
        asl a
        asl a
        sta ptr1                ; units are fewer than 64
        asl a
        rol ptr1+1
        adc ptr1                ; carry is clear
        bcc :+
        inc ptr1+1
        clc
:       adc OBJECTS
        sta ptr1
        lda ptr1+1
        adc OBJECTS+1
        adc #>MISSION
        sta ptr1+1
        rts
.endproc

; A = the tags of unit X
.proc tags
        jsr object
        ldy #11
        lda (ptr1),y
        rts
.endproc

; unit X counts from now on
.proc arrived
        ldy #0
        beq count
.endproc
; void __fastcall__ rules_lost(u8 unit)
.proc _rules_lost
        tax
        lda _un_flags,x
        and #SOVIET
        beq :+
        inc _ms_kills
:       ldy #8
.endproc                        ; go on
; Y: 0 tg_total, 8 tg_dead; keeps X
.proc count
        .assert _tg_dead = _tg_total + 8, error
        sty tmp2
        jsr tags
        ldy tmp2
@bit:   lsr a
        bcc :+
        pha
        lda _tg_total,y
        adc #0                  ; carry is set
        sta _tg_total,y
        pla
        clc
:       iny
        cmp #0
        bne @bit
        rts
.endproc

; void rules_go_on(void)
.proc _rules_go_on
        lda #0
        sta _ms_result
        sta _ms_lost
        rts
.endproc

; a wave of units that waited outside the world
.proc arrive
        sta wave
        ldx #0
@unit:  cpx _ve_n
        beq @done
        txa                     ; its line in the table of vehicles
        asl a
        asl a
        asl a
        adc VEHICLES            ; there are at most 24: carry is clear
        sta ptr1
        lda VEHICLES+1
        adc #>MISSION
        sta ptr1+1
        ldy #4
        lda (ptr1),y
        lsr a
        lsr a
        lsr a
        lsr a
        cmp wave
        bne @next
        jsr object
        ldy #2
        lda (ptr1),y
        sta _un_xl,x
        iny
        lda (ptr1),y
        sta _un_xh,x
        iny
        lda (ptr1),y
        sta _un_yl,x
        iny
        lda (ptr1),y
        sta _un_yh,x
        lda _un_flags,x
        ora #$80
        sta _un_flags,x
        jsr arrived
@next:  inx
        bne @unit
@done:  rts
.endproc

; void rules_tick(void)
.proc _rules_tick
        lda _ms_result
        jne none
        lda _g_tick             ; a quarter of the events
        and #3
        tax
@event: cpx NEVENTS
        bcs @goal
        lda _ms_fired,x
        bne :+
        stx which
        jsr event
        ldx which
:       inx
        inx
        inx
        inx
        bne @event
@goal:  lda _g_tick             ; one goal
        and #3
        tax
        cpx NGOALS
        bcs :+
        lda _ms_goal,x
        bne :+
        jsr goal
:       lda _ms_result
        bne none
        jsr scan
        lda _ms_result
        bne none
        lda _g_tick
        and #3
        cmp #3
        bne none
        lda _pl_dead
        beq @flies
        cmp #37
        bcc none
        lda #1
        sta _ms_lost
        clc
        jsr all_done
        bcs @partial
        lda LOST
        ldx LOST+1
        ldy #3
        bne end
@partial:
        lda PARTIAL
        ldx PARTIAL+1
        ldy #2
        bne end
@flies: sec
        jsr all_done
        bcc :+
        lda WON
        ldx WON+1
        ldy #1
        bne end
:       lda _ms_told
        bne none
        clc
        jsr all_done
        bcc none
        inc _ms_told
        lda RETURN
        ldx RETURN+1
        jmp _news
end:    sty _ms_result
        jmp _news
none:   rts
.endproc

; carry set: everything is done. But for the landing, if it comes clear
.proc all_done
        ror tmp1
        ldx NGOALS
@goal:  dex
        bmi @yes
        lda _ms_goal,x
        cmp #1
        beq @goal
        lda GO_TYPE,x
        cmp #PROTECT
        beq @goal
        cmp #LAND
        bne @no
        bit tmp1
        bpl @goal
@no:    clc
        rts
@yes:   sec
        rts
.endproc

; event X, if it is time
.proc event
        ldy EV_WHEN,x
        beq time
        dey
        beq alarm
        dey
        bne enter
        ldy EV_A,x              ; units with a tag destroyed
        lda EV_B,x
        jsr enough
        bcs now
        rts
time:   lda _g_tick
        cmp EV_A,x
        lda _g_tick+1
        sbc EV_A+16,x
        bcs now
        rts
alarm:  lda _ms_alarm
        bne now
no:     rts
enter:  lda _pl_dead
        bne no
        lda _fl_x
        cmp EV_A,x
        lda _fl_x+1
        sbc EV_A+16,x
        bcc no
        lda EV_B,x
        cmp _fl_x
        lda EV_B+16,x
        sbc _fl_x+1
        bcc no
now:    inc _ms_fired,x
        ldy EV_WHAT,x
        beq say
        dey
        bne air
        lda EV_ARG,x
        jmp arrive
air:    lda EV_ARG,x
        ldy EV_ARG+16,x
        pha
        tya
        tax
        pla
        jsr _fighters_wave
        tay
        bne no
        ldx which               ; no room: when some of them are gone
        dec _ms_fired,x
        rts
say:    lda EV_ARG,x
        ldy EV_ARG+16,x
        pha
        tya
        tax
        pla
        jmp _news
.endproc

; carry set: A of the units with tag Y are destroyed; A = 0: all of them.
; No, if there are none
.proc enough
        sta tmp1
        lda _tg_total,y
        beq @no
        lda tmp1
        bne :+
        lda _tg_total,y
        sta tmp1
:       lda _tg_dead,y
        cmp tmp1
        rts
@no:    clc
        rts
.endproc

; goal X, which is still open
.proc goal
        ldy GO_TAG,x
        lda GO_TYPE,x
        cmp #PROTECT
        beq protect
        cmp #LAND
        beq land
        lda GO_COUNT,x          ; destroy, stop
        jsr enough
        bcs done
no:     rts
protect:
        lda GO_COUNT,x
        bne :+
        lda _tg_total,y
:       sta tmp1
        lda _tg_total,y
        sec
        sbc _tg_dead,y
        cmp tmp1
        bcs no
        jmp failed
land:   lda _fl_ground
        beq no
        lda _pl_dead
        ora _fl_speed
        ora _fl_speed+1
        bne no
        lda _fl_x
        cmp HOME_X0
        lda _fl_x+1
        sbc HOME_X0+1
        bcc no
        lda HOME_X1
        cmp _fl_x
        lda HOME_X1+1
        sbc _fl_x+1
        bcc no
        stx which
        clc
        jsr all_done
        bcc no
        ldx which
done:   inc _ms_goal,x
        lda GO_DONE+4,x
        beq no                  ; the landing: no message
        ldy GO_DONE,x
        jmp say
.endproc

; goal X cannot be reached any more
.proc failed
        lda #2
        sta _ms_goal,x
        lda #3
        sta _ms_result
        ldy GO_FAIL,x
        lda GO_FAIL+4,x
.endproc                        ; go on
.proc say                       ; message A:Y
        tax
        tya
        jmp _news
.endproc

; one vehicle per tick: has it got through?
.proc scan
        ldx _ms_scan
        inc _ms_scan
        lda _ms_scan
        cmp _ve_n
        bcc :+
        lda #0
        sta _ms_scan
:       ldy _ms_stop
        bmi no
        lda _ms_goal,y
        bne no
        cpx _ve_n
        bcs no
        lda _un_flags,x
        bpl no
        lda GO_TAG,y
        tay
        lda bit_of,y
        sta tmp1
        jsr tags
        and tmp1
        beq no
        lda _un_w,x             ; its middle
        lsr a
        clc
        adc _un_xl,x
        sta tmp1
        lda _un_xh,x
        adc #0
        ldx _ms_stop
        tay
        lda tmp1
        cmp GO_X0,x
        tya
        sbc GO_X0+4,x
        bcc failed
no:     rts
.endproc
