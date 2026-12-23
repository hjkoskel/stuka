;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; impact.s -- what bullets and bombs do when they hit (weapons64.h) and
; blasts (blast.h). Reference: host/impact_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _weapons_start, _weapons_tick, _bomb_impact
        .export _blast_start, _blast, _blast_later, _blast_tick
        .import _fx_light, _cam_x
        .import _proj_step, _enemy_shot, _pr_type, _pr_kind, _pr_pen, _pr_age, _pr_life
        .import _pr_xl, _pr_xh, _pr_yl, _pr_yh, _pr_vxl, _pr_vxh, _pr_vyl, _pr_vyh
        .import _pr_grav, _pr_grav2, _hit_n, _hit_i, _hit_what
        .import _cam_bomb, _camera_impact, _hud_message, _sfx_at
        .import _fx_boom, _fx_dust, _fx_shake, _men_blast, _crater_add
        .import _unit_at, _unit_hit, _unit_damage, _units_blast, _near_dist
        .import _un_dmg, _units_hits, _impact_dive, _bomb_damage, _bomb_radius
        .import _ms_alarm, _pl_dead, _pl_bomb_hits, _fl_x, _fl_y
        .import _airframe_damage, _engine_damage
        .import _mul16_8, divide, dmg_times_y
        .importzp _g_x, _g_y, _nd_x, _nd_y, _nd_r, _m_a, _m_b
        .importzp _pn_kind, _pn_vx, _pn_vy

N       = 32
QUEUE   = 8
NONE    = 255
BULLET  = 1                     ; weapons64.h
BOMB    = 2
ENEMY   = 3
SOLID   = 1
WATER   = 2
THEIRS  = 4                     ; the Il-2's bombs
SFX_HIT = 4                     ; sound64.h
SFX_SPLASH = 5
SFX_EXPLO_SMALL = 6

.segment "BSS"
fifth:  .res 1
hk:     .res 1                  ; the hit at work
pi:     .res 1                  ; its projectile
what:   .res 1
unit:   .res 1
res:    .res 1
rad:    .res 1
reach:  .res 1
dist:   .res 1
at:     .res 4                  ; where
bq_xl:  .res QUEUE              ; stores that go up in a moment
bq_xh:  .res QUEUE
bq_yl:  .res QUEUE
bq_yh:  .res QUEUE
bq_r:   .res QUEUE
bq_n:   .res 1
bq_wait: .res 1

.segment "RODATA"
s_ric:  .asciiz "RICOCHET"
s_hit:  .asciiz "HIT"
s_kill: .asciiz "KILL"
msg_lo: .byte <s_ric, <s_hit, <s_kill
msg_hi: .byte >s_ric, >s_hit, >s_kill

.segment "CODE"

.segment "START"
.proc _weapons_start
        lda #0
        ldx #N-1
:       sta _pr_type,x
        dex
        bpl :-
        sta fifth
        rts
.endproc
.segment "CODE"

; void weapons_tick(void)
.proc _weapons_tick
        ldx fifth               ; the PC's 15/256 px per tick and tick,
        inx                     ; times 1.44: 21.6; bullets half of it
        cpx #5
        bcc :+
        ldx #0
:       stx fifth
        ldy #10
        txa
        beq :+
        iny
:       sty _pr_grav2
        ldy #22
        lsr a
        bcc :+
        dey
:       sty _pr_grav
        jsr _proj_step
        lda #0
        sta hk
loop:   ldx hk
        cpx _hit_n
        beq done
        ldy _hit_i,x
        lda _pr_type,y
        cmp #ENEMY
        bcs enemy
        cmp #BULLET
        beq bullet
        cpy _cam_bomb
        bne :+
        jsr spot
        jsr _camera_impact
:       lda hk
        jsr _bomb_impact
        jmp gone
enemy:  txa
        jsr _enemy_shot
gone:   ldx hk
        ldy _hit_i,x
        lda #0
        sta _pr_type,y
next:   inc hk
        bne loop
done:   ldx _cam_bomb           ; it left the world?
        cpx #NONE
        beq :+
        lda _pr_type,x
        cmp #BOMB
        beq :+
        lda #NONE
        sta _cam_bomb
:       rts

bullet: jsr spot
        lda what
        cmp #WATER
        jeq dust
        jsr target
        cmp #NONE
        jeq dust
        sta unit
        ldx pi
        lda _pr_pen,x
        cmp #4
        bcc :+                  ; a cannon shell slows down: 3/10 per tick
        lda _pr_age,x
        sta _m_a
        lda #0
        sta _m_a+1
        sta _m_b+1
        lda #77
        sta _m_b
        jsr _mul16_8
        sta res
        ldx pi
        lda _pr_pen,x
        sec
        sbc res
        bcc @least
        cmp #4
        bcs :+
@least: lda #3
:       sta _nd_r
        lda _pr_kind,x
        sta _pn_kind
        lda _pr_vxl,x
        sta _pn_vx
        lda _pr_vxh,x
        sta _pn_vx+1
        lda _pr_vyl,x
        sta _pn_vy
        lda _pr_vyh,x
        sta _pn_vy+1
        lda #1
        sta _ms_alarm
        lda unit
        jsr _unit_hit
        sta res
        jsr spot
        lda #SFX_HIT
        jsr _sfx_at
        ldx pi
        lda _pr_pen,x
        cmp #4
        jcc dust
        ldy res
        lda msg_lo,y
        ldx msg_hi,y
        jsr _hud_message
        lda res
        jne dust
        ldx pi                  ; the shell glances off: a quarter of its
        lda _pr_vxh,x           ; speed backward, and up
        cmp #$80
        ror a
        ror _pr_vxl,x
        cmp #$80
        ror a
        ror _pr_vxl,x
        sta _pr_vxh,x
        lda #0
        sta _pr_vyl,x
        sta _pr_kind,x
        sta _pr_pen,x
        sec
        sbc _pr_vxl,x
        sta _pr_vxl,x
        lda #0
        sbc _pr_vxh,x
        sta _pr_vxh,x
        lda #<-3
        sta _pr_vyh,x
        lda _pr_age,x
        clc
        adc #10
        sta _pr_life,x
        jmp next
dust:   jsr spot
        ldx what
        cpx #SOLID
        bne :+
        lda #3
        jsr _men_blast
:       jsr _fx_dust
        jmp gone
.endproc

; pi, what, g_x, g_y of hit hk
.proc spot
        ldy hk
        ldx _hit_i,y
        stx pi
        lda _hit_what,y
        sta what
        lda _pr_xl,x
        sta _g_x
        lda _pr_xh,x
        sta _g_x+1
        lda _pr_yl,x
        sta _g_y
        lda _pr_yh,x
        sta _g_y+1
        rts
.endproc

; A = the unit that is hit, or NONE
.proc target
        lda what
        bpl :+
        and #$7F
        rts
:       jmp _unit_at
.endproc

.proc keep                      ; g_x, g_y -> at
        ldx #1
:       lda _g_x,x
        sta at,x
        lda _g_y,x
        sta at+2,x
        dex
        bpl :-
        rts
.endproc

.proc back
        ldx #1
:       lda at,x
        sta _g_x,x
        lda at+2,x
        sta _g_y,x
        dex
        bpl :-
        rts
.endproc

; void __fastcall__ bomb_impact(u8 k)
.proc _bomb_impact
        sta hk
        jsr spot
        jsr keep
        ldx pi
        lda _pr_kind,x
        cmp #THEIRS
        beq :+
        lda #1
        sta _ms_alarm
:
        lda _pr_life,x          ; the dive angle, for the bonus
        bne :+
        lda #1
:       sta _impact_dive
        ldy _pr_kind,x
        lda _bomb_radius,y
        sta rad
        tya
        asl a
        tay
        lda _bomb_damage,y
        sta _un_dmg
        lda _bomb_damage+1,y
        sta _un_dmg+1
        lda #NONE
        sta unit
        lda what
        cmp #WATER
        beq water
        jsr target
        sta unit
        cmp #NONE
        beq :+
        lda _un_dmg+1           ; a direct hit
        lsr a
        sta _m_a+1
        lda _un_dmg
        ror a
        sta _m_a
        lda unit
        jsr _unit_damage
        jsr back
:       lda rad
        jsr _blast
        jmp count
water:  jsr _fx_dust
        lda #SFX_SPLASH
        jsr _sfx_at
        lda _un_dmg
        sta _m_a
        lda _un_dmg+1
        sta _m_a+1
        lda #3
        jsr divide
        lda _m_a
        sta _un_dmg
        lda _m_a+1
        sta _un_dmg+1
        lda rad
        lsr a
        jsr _units_blast
count:  ldy pi
        lda _pr_kind,y
        cmp #THEIRS
        beq :++
        ldx unit
        inx
        bne :+
        lda _units_hits
        beq :++
:       inc _pl_bomb_hits
:       lda #0
        sta _impact_dive
        rts
.endproc

; void __fastcall__ blast(u8 radius), at g_x, g_y, damage un_dmg
.proc _blast
        sta rad
        jsr keep
        lda rad
        cmp #20
        lda #0
        rol a
        jsr _fx_boom
        lda rad
        jsr _men_blast
        lda rad
        jsr _units_blast
        jsr back
        lda rad
        cmp #8
        lda #3
        bcc :+
        lda rad                 ; 2/5 of it
        asl a
        sta _m_a
        lda #0
        sta _m_a+1
        lda #5
        jsr divide
        lda _m_a
:       jsr _crater_add
        ldx #SFX_EXPLO_SMALL
        lda rad
        cmp #20
        bcc :+
        inx
        cmp #28
        bcc :+
        inx
:       txa
        jsr _sfx_at
        lda rad                 ; a large one in the picture: a white flash
        cmp #20
        bcc :+
        lda _g_x
        cmp _cam_x
        lda _g_x+1
        sbc _cam_x+1
        cmp #2
        bcs :+
        lda #7
        sta _fx_light
:       lda _pl_dead
        bne out
        ; caught in the blast: the reason for a minimum release altitude
        lda _fl_x
        sec
        sbc _g_x
        sta _nd_x
        lda _fl_x+1
        sbc _g_x+1
        sta _nd_x+1
        lda _fl_y
        sec
        sbc _g_y
        sta _nd_y
        lda _fl_y+1
        sbc _g_y+1
        sta _nd_y+1
        jsr _near_dist
        sta dist
        lda rad
        asl a
        sta reach
        sec
        sbc dist
        bcc out
        beq out
        sta res
        lda #5
        jsr _fx_shake
        ldy res                 ; damage * (reach - d) / reach / 6
        jsr dmg_times_y
        lda reach
        jsr divide
        lda #6
        jsr divide
        lda _m_a
        jsr _airframe_damage
        lda dist
        cmp rad
        bcs out
        lda res
        sta _m_a
        lda #0
        sta _m_a+1
        lda #3
        jsr divide
        lda _m_a
        jmp _engine_damage
out:    rts
.endproc

.segment "START"
.proc _blast_start
        lda #0
        sta bq_n
        sta bq_wait
        rts
.endproc
.segment "CODE"

; void __fastcall__ blast_later(u8 radius), at g_x, g_y; damage 6 * radius
.proc _blast_later
        ldx bq_n
        cpx #QUEUE
        beq @out
        sta bq_r,x
        lda _g_x
        sta bq_xl,x
        lda _g_x+1
        sta bq_xh,x
        lda _g_y
        sta bq_yl,x
        lda _g_y+1
        sta bq_yh,x
        inc bq_n
        txa
        bne @out
        lda #2                  ; in steps of 2 ticks
        sta bq_wait
@out:   rts
.endproc

; void blast_tick(void)
.proc _blast_tick
        lda bq_n
        beq @out
        dec bq_wait
        bne @out
        lda bq_xl
        sta _g_x
        lda bq_xh
        sta _g_x+1
        lda bq_yl
        sta _g_y
        lda bq_yh
        sta _g_y+1
        lda bq_r                ; * 6
        pha
        asl a
        adc bq_r
        asl a
        sta _un_dmg
        lda #0
        rol a
        sta _un_dmg+1
        dec bq_n
        ldx #0
@shift: cpx bq_n
        beq @go
        lda bq_xl+1,x
        sta bq_xl,x
        lda bq_xh+1,x
        sta bq_xh,x
        lda bq_yl+1,x
        sta bq_yl,x
        lda bq_yh+1,x
        sta bq_yh,x
        lda bq_r+1,x
        sta bq_r,x
        inx
        bne @shift
@go:    lda #1
        sta bq_wait
        pla
        jmp _blast
@out:   rts
.endproc
