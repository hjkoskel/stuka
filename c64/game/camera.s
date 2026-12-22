;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; camera.s -- where the view goes (camera.h).
; Reference: host/camera_host.c

        .setcpu "6502"
        .export _camera_start, _camera_impact, _camera_tick
        .export _cam_x, _cam_y, _cam_bomb
        .import _fl_x, _fl_y, _fl_vx, _fl_vy, _fl_ground, _pl_dive, _world_w
        .import _pr_xl, _pr_xh, _pr_yl, _pr_yh, _pr_vxl, _pr_vxh, _pr_vyl, _pr_vyh
        .import _ground_y
        .importzp _g_x, _g_y

NONE    = 255
VIEW_W  = 304
VIEW_H  = 160
LOWER   = VIEW_H * 2 / 3
HOLD    = 33                    ; 1.3 s

.segment "ZPVARS": zeropage
tx:     .res 2                  ; where it wants to be
ty:     .res 2
v:      .res 2
near:   .res 1

.segment "BSS"
_cam_x: .res 2
_cam_y: .res 2
_cam_bomb: .res 1
x4:     .res 2                  ; in quarter px
y4:     .res 2
right_end: .res 2               ; the last tx
hold:   .res 1
hit_x:  .res 2
hit_y:  .res 2
snap:   .res 1

.segment "HICODE1"

.segment "START"
.proc _camera_start
        lda #NONE
        sta _cam_bomb
        lda #0
        sta hold
        lda _world_w
        sec
        sbc #<(VIEW_W + 8)
        sta right_end
        lda _world_w+1
        sbc #>(VIEW_W + 8)
        sta right_end+1
        rts
.endproc

.segment "HICODE1"

; void camera_impact(void), at g_x, g_y
.proc _camera_impact
        ldx #1
:       lda _g_x,x
        sta hit_x,x
        lda _g_y,x
        sta hit_y,x
        dex
        bpl :-
        lda #NONE
        sta _cam_bomb
        lda #HOLD
        sta hold
        rts
.endproc

; v = AX >> Y, with its sign. Returns A = the low byte
.proc asr
        sta v
        txa
@bit:   cmp #$80
        ror a
        ror v
        dey
        bne @bit
        sta v+1
        lda v
        rts
.endproc

.macro ADDV to                  ; to += v
        clc
        lda to
        adc v
        sta to
        lda to+1
        adc v+1
        sta to+1
.endmacro

.macro SUBI to, n
        lda to
        sec
        sbc #<(n)
        sta to
        lda to+1
        sbc #>(n)
        sta to+1
.endmacro

.proc follow_player
        lda _fl_vx              ; tx = where it is in 0.7 s:
        ldx _fl_vx+1            ; x + (vx >> 4) + (vx >> 7)
        ldy #4
        jsr asr
        clc
        adc _fl_x
        sta tx
        lda v+1
        adc _fl_x+1
        sta tx+1
        lda v
        ldx v+1
        ldy #3
        jsr asr
        ADDV tx

        lda _fl_vy              ; ty = y + (vy >> 6) + (vy >> 7)
        ldx _fl_vy+1
        ldy #6
        jsr asr
        clc
        adc _fl_y
        sta ty
        lda v+1
        adc _fl_y+1
        sta ty+1
        lda v
        ldx v+1
        ldy #1
        jsr asr
        ADDV ty

        lda _fl_ground
        bne @level
        lda _pl_dive
        bmi @level
        cmp #21
        bcc @level
        lda #100                ; in a dive the target matters more
        sec                     ; than the sky
        sbc _pl_dive
        bmi @min
        cmp #26
        bcs :+
@min:   lda #26
:       sta v
        lda ty
        sec
        sbc v
        sta ty
        lda ty+1
        sbc #0
        sta ty+1
        jmp @x

@level: SUBI ty, VIEW_H / 2
        lda tx                  ; low: keep the ground in view, but the
        ldx tx+1                ; aircraft too
        jsr _ground_y
        sec
        sbc #VIEW_H - 16
        sta v
        txa
        sbc #0
        sta v+1
        lda ty                  ; only when v > ty
        cmp v
        lda ty+1
        sbc v+1
        bvc :+
        eor #$80
:       bpl @x
        lda _fl_y               ; the smaller of v and y - 28
        sec
        sbc #28
        sta ty
        lda _fl_y+1
        sbc #0
        sta ty+1
        lda v
        cmp ty
        lda v+1
        sbc ty+1
        bvc :+
        eor #$80
:       bpl @x
        lda v
        sta ty
        lda v+1
        sta ty+1
@x:     SUBI tx, VIEW_W / 2
        rts
.endproc

.proc _camera_tick
        sta snap
        lda #0
        sta near
        ldy _cam_bomb
        cpy #NONE
        beq @hold
        inc near                ; where the bomb is in 0.3 s, two thirds
                                ; down the view
        lda _pr_vxl,y
        ldx _pr_vxh,y
        ldy #5
        jsr asr
        ldy _cam_bomb
        clc
        adc _pr_xl,y
        sta tx
        lda v+1
        adc _pr_xh,y
        sta tx+1
        lda _pr_vyl,y
        ldx _pr_vyh,y
        ldy #5
        jsr asr
        ldy _cam_bomb
        clc
        adc _pr_yl,y
        sta ty
        lda v+1
        adc _pr_yh,y
        sta ty+1
        jmp @lower
@hold:  lda hold
        beq @player
        dec hold
        lda hit_x
        sta tx
        lda hit_x+1
        sta tx+1
        lda hit_y
        sta ty
        lda hit_y+1
        sta ty+1
@lower: SUBI tx, VIEW_W / 2
        SUBI ty, LOWER
        jmp @clamp
@player:
        jsr follow_player

@clamp: lda tx+1
        bpl @right
        lda #0
        sta tx
        sta tx+1
        beq @quarter
@right: lda right_end
        cmp tx
        lda right_end+1
        sbc tx+1
        bcs @quarter
        lda right_end
        sta tx
        lda right_end+1
        sta tx+1

@quarter:
        asl tx
        rol tx+1
        asl tx
        rol tx+1
        asl ty
        rol ty+1
        asl ty
        rol ty+1
        lda snap
        beq @glide
        lda tx
        sta x4
        lda tx+1
        sta x4+1
        lda ty
        sta y4
        lda ty+1
        sta y4+1
        jmp @ground

@glide: ldy #3                  ; an eighth of the way, or a quarter
        lda near
        beq :+
        dey
:       lda tx
        sec
        sbc x4
        pha
        lda tx+1
        sbc x4+1
        tax
        pla
        jsr asr
        ADDV x4
        ldy #3
        lda near
        beq :+
        ldy #1
:       lda ty
        sec
        sbc y4
        pha
        lda ty+1
        sbc y4+1
        tax
        pla
        jsr asr
        ADDV y4
        lda near
        bne @ground
        lda v                   ; + 1/32
        ldx v+1
        ldy #2
        jsr asr
        ADDV y4

@ground:
        lda x4+1
        lsr a
        sta _cam_x+1
        lda x4
        ror a
        lsr _cam_x+1
        ror a
        sta _cam_x
        clc                     ; only a strip of underground:
        adc #<(VIEW_W / 2)      ; y <= min(ground + 44, 1024) - VIEW_H
        pha
        lda _cam_x+1
        adc #>(VIEW_W / 2)
        tax
        pla
        jsr _ground_y
        clc
        adc #44
        sta v
        txa
        adc #0
        cmp #4
        bcc :+
        lda #0
        sta v
        lda #4
:       sta v+1
        SUBI v, VIEW_H
        asl v
        rol v+1
        asl v
        rol v+1
        lda v                   ; v < y4?
        cmp y4
        lda v+1
        sbc y4+1
        bvc :+
        eor #$80
:       bpl @top
        lda v
        sta y4
        lda v+1
        sta y4+1
@top:   lda y4+1
        bpl :+
        lda #0
        sta y4
        sta y4+1
:       lsr a
        sta _cam_y+1
        lda y4
        ror a
        lsr _cam_y+1
        ror a
        sta _cam_y
        rts
.endproc
