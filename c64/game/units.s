;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; units.s -- searches among the ground units (units64.h).
; Reference: host/units_host.c

        .setcpu "6502"
        .export _unit_at, _units_cover, _unit_near, _near_dist
        .export _un_n, _un_flags, _un_xl, _un_xh, _un_yl, _un_yh, _un_w, _un_h
        .export _un_cl, _un_ch, _un_cols
        .exportzp _nd_x, _nd_y, _nd_r, _nd_d
        .export _units_start, _units_tick, _unit_hit, _unit_damage, _units_blast
        .export _un_type, _un_hp, _un_dmg, _units_hits, _units_dying, _impact_dive
        .import _ve_n, _ve_kind, _ve_speed, _ve_drop, _ve_al, _ve_ah
        .import _ve_r0l, _ve_r0h, _ve_r1l, _ve_r1h, _ve_mode, _ve_lead
        .import _ve_ofl, _ve_ofh, _ve_step, _ve_xf, _veh_clear
        .import _unit_hp, _unit_front, _unit_top, _unit_rear, _unit_points
        .import _unit_burn, _unit_second, _unit_speed, _unit_kind
        .import _g_busy, _at_map, _pl_score, _fx_boom, _fx_fire, _hud_message
        .import _blast_later, divide, dmg_times_y, _rules_lost
        .importzp _g_x, _g_y, _m_a, _pn_kind, _pn_vx, _pn_vy

N       = 64
NONE    = 255
MISSION = $A000                 ; mission64.h
MF_NOBJECTS = 59
MF_OBJECTS  = 60
MF_NVEH     = 64
MF_VEHICLES = 65
SOVIET  = 2                     ; un_flags
LEFT    = 4
WRECK   = 16
DYING   = 16

.segment "ZPVARS": zeropage
_nd_x:  .res 2
_nd_y:  .res 2
_nd_r:  .res 1
_nd_d:  .res 1
src:    .res 2
to:     .res 2
tmp:    .res 2

.segment "BSS"
_un_n:  .res 1
_un_type: .res N
_un_hp: .res 2*N
_un_dmg: .res 2
_units_hits: .res 1
_impact_dive: .res 1
_units_dying: .res 1            ; destroyed units wait: one per tick goes up
dying:  .res DYING
dying_dive: .res DYING
who:    .res 1
near:   .res 1
dive:   .res 1
foot:   .res 2
rubble: .res 2                  ; the columns of ruins, unit after unit

.segment "LOWBSS"
_un_flags: .res N               ; bit 7: alive
_un_xl: .res N
_un_xh: .res N
_un_yl: .res N
_un_yh: .res N
_un_w:  .res N
_un_h:  .res N
_un_cl: .res N
_un_ch: .res N
_un_cols: .res N

.segment "CODE"

; u8 unit_at(void): the living unit with g_x, g_y in its box, or NONE
.proc _unit_at
        ldx #0
loop:   cpx _un_n
        bcs none
        lda _un_flags,x
        bpl next
        lda _g_x
        sec
        sbc _un_xl,x
        tay
        lda _g_x+1
        sbc _un_xh,x
        bne next
        tya
        cmp _un_w,x
        bcs next
        lda _g_y
        sec
        sbc _un_yl,x
        tay
        lda _g_y+1
        sbc _un_yh,x
        bne next
        tya
        cmp _un_h,x
        bcs next
        txa
        ldx #0
        rts
next:   inx
        bne loop
none:   lda #NONE
        ldx #0
        rts
.endproc

; u8 __fastcall__ units_cover(u16 col): 1 if a living unit has that column
.proc _units_cover
        sta _nd_x
        stx _nd_x+1
        ldx _ve_n               ; vehicles come first and have no columns
loop:   cpx _un_n
        bcs no
        lda _un_flags,x
        bpl next
        lda _nd_x
        sec
        sbc _un_cl,x
        tay
        lda _nd_x+1
        sbc _un_ch,x
        bne next
        tya
        cmp _un_cols,x
        bcs next
        lda #1
        ldx #0
        rts
next:   inx
        bne loop
no:     lda #0
        tax
        rts
.endproc

; the distance of p from the span lo,hi + size, or on to "next" when it is
; more than nd_r
.macro SPAN lo, hi, size, p, out
        .local inside, right, zero, done
        lda lo,x
        sec
        sbc p
        sta out
        lda hi,x
        sbc p+1
        bmi right
        bne next
        lda _nd_r
        cmp out
        bcc next
        bcs done
right:  lda p
        sec
        sbc lo,x
        tay
        lda p+1
        sbc hi,x
        sta out+1
        tya
        sec
        sbc size,x
        sta out
        lda out+1
        sbc #0
        bmi zero
        bne next
        lda _nd_r
        cmp out
        bcc next
        bcs done
zero:   lda #0
        sta out
done:
.endmacro

; u8 __fastcall__ unit_near(u8 i): the next living unit from i on whose
; box is not more than nd_r from g_x, g_y, or NONE; nd_d = the distance
.proc _unit_near
        tax
loop:   cpx _un_n
        bcs none
        lda _un_flags,x
        bpl next
        SPAN _un_xl, _un_xh, _un_w, _g_x, _nd_x
        jmp yspan
none:   lda #NONE
        ldx #0
        rts
next:   inx
        jmp loop
yspan:  SPAN _un_yl, _un_yh, _un_h, _g_y, _nd_y
        jsr octagon
        sta _nd_d
        lda _nd_r
        cmp _nd_d
        bcc next
        txa
        ldx #0
        rts
.endproc

; A = the larger + 3/8 of the smaller of nd_x, nd_y (0-180): never more
; than 7 % off a circle
.proc octagon
        ldy _nd_x
        lda _nd_y
        cmp _nd_x
        bcc :+
        tay
        lda _nd_x
:       lsr a
        lsr a
        sta _nd_d
        lsr a
        clc
        adc _nd_d
        sty _nd_d
        clc
        adc _nd_d
        rts
.endproc

; u8 near_dist(void): the length of nd_x, nd_y in px, at most 255
.proc _near_dist
        ldx #2                  ; |nd_y|, |nd_x|
axis:   lda _nd_x+1,x
        bpl plus
        lda #0
        sec
        sbc _nd_x,x
        sta _nd_x,x
        lda #0
        sbc _nd_x+1,x
plus:   bne far
        lda _nd_x,x
        cmp #181
        bcs far
        dex
        dex
        bpl axis
        ldx #0
        jmp octagon
far:    lda #255
        ldx #0
        rts
.endproc

.segment "RODATA"
s_steep: .asciiz "STEEP DIVE BONUS"
s_lost: .asciiz "FRIENDLY UNIT LOST!"

.segment "CODE"

; src += A
.proc skip
        clc
        adc src
        sta src
        bcc :+
        inc src+1
:       rts
.endproc

.segment "START"
; void units_start(void): the file's records (tools/mkmission.py) into arrays
.proc _units_start
        lda MISSION+MF_OBJECTS
        sta src
        lda MISSION+MF_OBJECTS+1
        clc
        adc #>MISSION
        sta src+1
        lda MISSION+MF_NOBJECTS
        sta _un_n
        ldx #0
        stx _units_dying
        stx _impact_dive
unit:   cpx _un_n
        beq cars
        txa
        clc
        adc #<_un_flags
        sta to
        lda #>_un_flags
        adc #0
        sta to+1
        ldy #0
        lda (src),y
        sta _un_type,x
        asl a
        tay
        lda _unit_hp,y
        sta tmp
        lda _unit_hp+1,y
        sta tmp+1
        txa
        asl a
        tay
        lda tmp
        sta _un_hp,y
        lda tmp+1
        sta _un_hp+1,y
        ldy #1                  ; flags to cols: N bytes apart
field:  lda (src),y
        sty tmp
        ldy #0
        sta (to),y
        ldy tmp
        lda to
        clc
        adc #N
        sta to
        bcc :+
        inc to+1
:       iny
        cpy #11
        bne field
        lda _un_flags,x
        and #WRECK
        bne :+
        lda _un_flags,x
        ora #$80
        sta _un_flags,x
:       lda #12
        jsr skip
        inx
        bne unit

cars:   lda src
        sta rubble
        lda src+1
        sta rubble+1
        lda MISSION+MF_NVEH
        sta _ve_n
        lda MISSION+MF_VEHICLES
        sta src
        lda MISSION+MF_VEHICLES+1
        clc
        adc #>MISSION
        sta src+1
        ldx #0
car:    cpx _ve_n
        beq done
        ldy _un_type,x
        lda _unit_kind,y
        sta _ve_kind,x
        lda _unit_speed,y
        sta _ve_speed,x
        ldy _un_h,x
        dey
        tya
        sta _ve_drop,x
        lda _un_cl,x            ; its pictures
        sta _ve_al,x
        lda _un_ch,x
        clc
        adc #>MISSION
        sta _ve_ah,x
        ldy #0
        lda (src),y
        sta _ve_r0l,x
        iny
        lda (src),y
        sta _ve_r0h,x
        iny
        lda (src),y
        sta _ve_r1l,x
        iny
        lda (src),y
        sta _ve_r1h,x
        iny
        lda (src),y
        and #15
        sta _ve_mode,x
        cmp (src),y
        beq :+
        lda _un_flags,x         ; it arrives later (rules.s)
        and #$7F
        sta _un_flags,x
        lda #$60
        sta _un_xh,x
:
        iny
        lda (src),y
        sta _ve_lead,x
        iny
        lda (src),y
        sta _ve_ofl,x
        iny
        lda (src),y
        sta _ve_ofh,x
        lda #0
        sta _ve_step,x
        sta _ve_xf,x
        lda #8
        jsr skip
        inx
        bne car
done:   jmp _veh_clear
.endproc

.segment "CODE"

; void units_tick(void): one of the dying goes up
.proc _units_tick
        dec _units_dying
        ldy _units_dying
        lda dying_dive,y
        sta dive
        ldx dying,y
        stx who
        lda #1
        sta _g_busy
        lda _un_flags,x
        and #$7F
        sta _un_flags,x
        txa
        jsr _rules_lost
        ldx who
        lda _un_cols,x
        beq boom
        sta tmp                 ; a structure: its rubble
        lda rubble
        sta src
        lda rubble+1
        sta src+1
        ldy #0
sum:    cpy who
        beq found
        lda _un_cols,y
        jsr skip
        iny
        bne sum
found:  lda _at_map
        clc
        adc _un_cl,x
        sta to
        lda _at_map+1
        adc _un_ch,x
        sta to+1
        ldy #0
col:    lda (src),y
        cmp #NONE               ; a neighbour's
        beq :+
        sta (to),y
:       iny
        cpy tmp
        bne col

boom:   lda _un_w,x
        lsr a
        clc
        adc _un_xl,x
        sta _g_x
        lda _un_xh,x
        adc #0
        sta _g_x+1
        lda _un_yl,x
        clc
        adc _un_h,x
        sta foot
        lda _un_yh,x
        adc #0
        sta foot+1
        lda _un_h,x
        lsr a
        jsr above
        lda _un_w,x
        cmp #30
        lda #0
        rol a
        jsr _fx_boom
        lda #3
        jsr above
        ldx who
        ldy _un_type,x
        lda _unit_burn,y
        beq :+
        jsr _fx_fire
:       ldx who
        ldy _un_type,x
        lda _unit_points,y
        sta tmp
        lda #0
        sta tmp+1
        lda _un_flags,x
        and #SOVIET
        beq ours
        lda dive
        cmp #70
        bcc :+
        lda tmp                 ; half as much again
        lsr a
        clc
        adc tmp
        sta tmp
        rol tmp+1
        lda #<s_steep
        ldx #>s_steep
        jsr _hud_message
:       lda _pl_score
        clc
        adc tmp
        sta _pl_score
        lda _pl_score+1
        adc tmp+1
        jmp scored
ours:   asl tmp
        rol tmp+1
        lda #<s_lost
        ldx #>s_lost
        jsr _hud_message
        lda _pl_score
        sec
        sbc tmp
        sta _pl_score
        lda _pl_score+1
        sbc tmp+1
scored: sta _pl_score+1
        lda #4
        jsr above
        ldx who
        ldy _un_type,x
        lda _unit_second,y
        beq :+
        jmp _blast_later
:       rts

above:  sta _g_y                ; g_y = A px above its foot
        lda foot
        sec
        sbc _g_y
        sta _g_y
        lda foot+1
        sbc #0
        sta _g_y+1
        rts
.endproc

; takes m_a hit points from unit X. Carry set: that destroys it
.proc apply
        lda _m_a
        ora _m_a+1
        beq no
        txa
        asl a
        tay
        lda _un_hp,y
        ora _un_hp+1,y
        beq no                  ; it is dying already
        lda _un_hp,y
        sec
        sbc _m_a
        sta tmp
        lda _un_hp+1,y
        sbc _m_a+1
        bcc dies
        sta tmp+1
        ora tmp
        beq dies
        lda tmp
        sta _un_hp,y
        lda tmp+1
        sta _un_hp+1,y
no:     clc
        rts
dies:   lda #0
        sta _un_hp,y
        sta _un_hp+1,y
        lda _units_dying
        cmp #DYING
        bcc :+
        txa
        pha
        jsr _units_tick
        pla
        tax
:       ldy _units_dying
        txa
        sta dying,y
        lda _impact_dive
        sta dying_dive,y
        inc _units_dying
        sec
        rts
.endproc

; void __fastcall__ unit_damage(u8 i): m_a from above
.proc _unit_damage
        tax
        lda _un_flags,x
        bpl out
        ldy _un_type,x
        lda _unit_top,y
        beq :+
        clc                     ; * 2 / (armour + 2)
        adc #2
        asl _m_a
        rol _m_a+1
        jsr divide
:       jmp apply
out:    rts
.endproc

; u8 __fastcall__ unit_hit(u8 i): by a round with pn_vx, pn_vy, pn_kind, nd_r
.proc _unit_hit
        tax
        ldy _un_type,x
        lda _pn_vx+1            ; |vx| < vy: from above
        sta tmp+1
        lda _pn_vx
        bit _pn_vx+1
        bpl :+
        lda #0
        sec
        sbc _pn_vx
        pha
        lda #0
        sbc _pn_vx+1
        sta tmp+1
        pla
:       cmp _pn_vy
        lda tmp+1
        sbc _pn_vy+1
        bvc :+
        eor #$80
:       bmi top
        lda _pn_vx+1            ; to the right: into the rear of what
        bmi left                ; drives to the right
        ora _pn_vx
        beq left
        lda _un_flags,x
        and #LEFT
        beq rear
        bne front
left:   lda _un_flags,x
        and #LEFT
        bne rear
front:  lda _unit_front,y
        clc
        bcc test
top:    lda _unit_top,y
        sec
        bcs test
rear:   lda _unit_rear,y
        sec
test:   ror tmp                 ; bit 7: not the front
        cmp _nd_r
        bcs none
        tay
        lda #0
        sta _m_a+1
        lda _pn_kind
        sta _m_a
        cpy #0
        beq :+
        bit tmp
        bpl :+
        lsr a                   ; the engine and the fuel are there
        clc
        adc _m_a
        sta _m_a
        rol _m_a+1
:       jsr apply
        lda #1                  ; UH_HIT, UH_KILL
        adc #0
        ldx #0
        rts
none:   lda #0                  ; UH_RICOCHET
        tax
        rts
.endproc

; void __fastcall__ units_blast(u8 radius), at g_x, g_y, damage un_dmg
.proc _units_blast
        sta _nd_r
        lda #0
        sta _units_hits
        sta near
loop:   lda near
        jsr _unit_near
        cmp #NONE
        beq out
        sta near
        tax
        lda _un_flags,x
        and #SOVIET
        beq :+
        inc _units_hits
:       lda _nd_r               ; * (radius - distance + 2) / (radius + 2)
        sec
        sbc _nd_d
        clc
        adc #2
        tay
        jsr dmg_times_y
        lda _nd_r
        clc
        adc #2
        jsr divide
        lda near
        jsr _unit_damage
        inc near
        bne loop
out:    rts
.endproc
