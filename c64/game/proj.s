;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; proj.s -- moves and draws bullets and bombs (weapons64.h, overlay.h).
; Reference: host/proj_host.c, host/overlay_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _proj_step, _proj_draw, _proj_new
        .exportzp _pn_x, _pn_y, _pn_vx, _pn_vy, _pn_kind
        .export _pr_type, _pr_kind, _pr_pen, _pr_age, _pr_life, _pr_crutch
        .export _pr_xf, _pr_xl, _pr_xh, _pr_yf, _pr_yl, _pr_yh
        .export _pr_vxl, _pr_vxh, _pr_vyl, _pr_vyh
        .export _pr_grav, _pr_grav2, _pr_cdx, _pr_cdy
        .export _hit_n, _hit_i, _hit_what
        .import _ground_hit_at, _ov_dot, _ov_dot2, _ov_col, _band_y, _world_w
        .import veh_test, _pale_y
        .import _pl_dead, _fl_x, _fl_y, _plane_hit
        .importzp _g_x, _g_y, _ov_role, veh_y

N       = 32
BULLET  = 1
BOMB    = 2
ENEMY   = 3                     ; a bullet of theirs
SHELL   = 4                     ; the same with a fuse: pr_life
HIT_FUSE  = 3                   ; what it hit: its time is up
HIT_PLANE = 4
MAXHITS = 8

.segment "ZPVARS": zeropage
pi:     .res 1
cnt:    .res 1
sx:     .res 3                  ; a quarter step
sy:     .res 3
bx:     .res 2
by:     .res 2
_pn_x:  .res 2
_pn_y:  .res 2
_pn_vx: .res 2
_pn_vy: .res 2
_pn_kind: .res 1
half:   .res 1
high:   .res 1
low = half

.segment "BSS"
_pr_type: .res N
_pr_kind: .res N
_pr_pen:  .res N
_pr_age:  .res N
_pr_life: .res N
_pr_crutch: .res N
_pr_xf:   .res N
_pr_xl:   .res N
_pr_xh:   .res N
_pr_yf:   .res N
_pr_yl:   .res N
_pr_yh:   .res N
_pr_vxl:  .res N
_pr_vxh:  .res N
_pr_vyl:  .res N
_pr_vyh:  .res N
_pr_grav: .res 1
_pr_grav2: .res 1
_pr_cdx:  .res 2
_pr_cdy:  .res 2
_hit_n:   .res 1
_hit_i:   .res MAXHITS
_hit_what: .res MAXHITS

.segment "RODATA"
; the pool by type: ours, bombs, theirs, theirs
first:  .byte 0, 26, 14, 14
behind: .byte 14, 32, 26, 26
.segment "HICODE2"

; adds the signed 8.8 value at lo,hi (Y = its sign) to a 16.8 position
.macro ADDPOS f, l, h, lo, hi
        clc
        lda f,x
        adc lo
        sta f,x
        lda l,x
        adc hi
        sta l,x
        tya
        adc h,x
        sta h,x
.endmacro

; adds the step at s (8.8, and its sign) to a 16.8 position, and puts the new
; one into pos and pos2
.macro STEP f, l, h, s, pos, pos2
        clc
        lda f,x
        adc s
        sta f,x
        lda l,x
        adc s+1
        sta l,x
        sta pos
        .ifnblank pos2
        sta pos2
        .endif
        lda h,x
        adc s+2
        sta h,x
        sta pos+1
        .ifnblank pos2
        sta pos2+1
        .endif
.endmacro

; Y = 0 or $FF: the sign of a value whose high byte is at hi
.macro SIGN hi
        .local plus
        ldy #0
        lda hi
        bpl plus
        dey
plus:
.endmacro

; u8 __fastcall__ proj_new(u8 type)
.proc _proj_new
        tay
        ldx behind-1,y
        stx cnt
        ldx first-1,y
@find:  lda _pr_type,x
        beq @free
        inx
        cpx cnt
        bne @find
        lda #255
        ldx #0
        rts
@free:  tya
        sta _pr_type,x
        lda _pn_kind
        sta _pr_kind,x
        lda #0
        sta _pr_pen,x
        sta _pr_age,x
        sta _pr_life,x
        sta _pr_crutch,x
        sta _pr_xf,x
        sta _pr_yf,x
        lda _pn_x
        sta _pr_xl,x
        lda _pn_x+1
        sta _pr_xh,x
        lda _pn_y
        sta _pr_yl,x
        lda _pn_y+1
        sta _pr_yh,x
        lda _pn_vx
        sta _pr_vxl,x
        lda _pn_vx+1
        sta _pr_vxh,x
        lda _pn_vy
        sta _pr_vyl,x
        lda _pn_vy+1
        sta _pr_vyh,x
        txa
        ldx #0
        rts
.endproc

.proc _proj_step
        lda #0
        sta _hit_n
        ldx #N-1
loop:  lda _pr_type,x
        bne live
next:  dex
        bpl loop
        rts
kill:  lda #0
        sta _pr_type,x
        beq next
live:  inc _pr_age,x
        bne :+
        dec _pr_age,x
:       cmp #BOMB
        beq bomb
        ldy _pr_life,x
        tya
        cmp _pr_age,x
        bcs move
        lda _pr_type,x
        cmp #SHELL
        bne kill
        lda #HIT_FUSE
        jmp hit
bomb:  lda _pr_crutch,x        ; the trapeze swings it away
        beq move
        dec _pr_crutch,x
        SIGN _pr_cdx+1
        ADDPOS _pr_xf, _pr_xl, _pr_xh, _pr_cdx, _pr_cdx+1
        SIGN _pr_cdy+1
        ADDPOS _pr_yf, _pr_yl, _pr_yh, _pr_cdy, _pr_cdy+1

move:  lda _pr_type,x
        cmp #ENEMY
        bcc :+
        lda #40                 ; close to the aircraft?
        jsr within
        jcc near
:       SIGN {_pr_vyh,x}
        clc                     ; still above the terrain?
        lda _pr_yf,x
        adc _pr_vyl,x
        sta sy
        lda _pr_yl,x
        adc _pr_vyh,x
        sta sy+1
        tya
        adc _pr_yh,x
        sta sy+2
        lda sy+1
        cmp _band_y
        lda sy+2
        sbc _band_y+1
        bmi @high
        lda _pr_type,x
        cmp #ENEMY
        bcc near
        lda #1
        bne :+
@high: lda #0
:      sta low
        lda sy
        sta _pr_yf,x
        lda sy+1
        sta _pr_yl,x
        lda sy+2
        sta _pr_yh,x
        SIGN {_pr_vxh,x}
        ADDPOS _pr_xf, _pr_xl, _pr_xh, {_pr_vxl,x}, {_pr_vxh,x}
        lda low
        bne :+
        jmp fall
:      stx pi                  ; theirs, away from the aircraft: one test
        sta cnt
        lda _pr_xl,x
        sta _g_x
        lda _pr_xh,x
        sta _g_x+1
        lda sy+1
        sta _g_y
        lda sy+2
        sta _g_y+1
        jsr _ground_hit_at
        ldx pi
        tay
        jne hit
        jmp fall

near:  stx pi                  ; in 1, 2 or 4 steps, each tested
        lda _pr_vxl,x
        sta sx
        lda _pr_vyl,x
        sta sy
        lda _pr_vyh,x
        sta sy+1
        bpl :+
        eor #$FF
:      sta cnt
        lda _pr_vxh,x
        sta sx+1
        bpl :+
        eor #$FF
:      ora cnt
        ldy #1
        cmp #4                  ; 4 px or more per tick
        bcc @set
        cmp #8
        jsr halve               ; keeps the carry
        ldy #2
        bcc @set
        jsr halve
        ldy #4
@set:   sty cnt
        ldy #0
        lda sx+1
        bpl :+
        dey
:       sty sx+2
        ldy #0
        lda sy+1
        bpl :+
        dey
:       sty sy+2
        lda _pr_type,x
        cmp #ENEMY
        bcs theirs
ours:   STEP _pr_xf, _pr_xl, _pr_xh, sx, _g_x
        STEP _pr_yf, _pr_yl, _pr_yh, sy, _g_y, veh_y
        jsr _ground_hit_at
        bne @hit
        jsr veh_test
        bne @hit
        ldx pi
        dec cnt
        bne ours
        jmp fall
@hit:   ldx pi
        jmp hit

theirs: STEP _pr_xf, _pr_xl, _pr_xh, sx, _g_x
        STEP _pr_yf, _pr_yl, _pr_yh, sy, _g_y
        lda cnt                 ; the ground only at the end
        cmp #1
        bne plane
        jsr _ground_hit_at
        ldx pi
        tay
        bne hit
plane:  lda #16                 ; our aircraft?
        jsr within
        bcs missed
        txa
        jsr _plane_hit
        ldx pi
        tay
        beq missed
        lda #HIT_PLANE
        bne hit                 ; always
missed: dec cnt
        bne theirs

fall:  lda _pr_type,x
        cmp #SHELL              ; a fast one, for a short time
        beq world
        cmp #BOMB
        bne light
        lda _pr_grav
        bne g
light: lda _pr_grav2
g:     clc
        adc _pr_vyl,x
        sta _pr_vyl,x
        bcc :+
        inc _pr_vyh,x
:
world:  lda _pr_xl,x            ; out of the world?
        cmp _world_w
        lda _pr_xh,x
        sbc _world_w+1
        bcs gone               ; also left of it: unsigned
        jmp next
gone:  jmp kill

hit:   ldy _hit_n              ; A = what
        cpy #MAXHITS
        bcs gone
        sta _hit_what,y
        txa
        sta _hit_i,y
        inc _hit_n
        jmp next
.endproc

; half steps: sx, sy / 2. Keeps the carry
.proc halve
        php
        lda sx+1
        cmp #$80
        ror sx+1
        ror sx
        lda sy+1
        cmp #$80
        ror sy+1
        ror sy
        plp
        rts
.endproc

; carry clear: projectile X is less than A px from the aircraft both ways,
; and that is still flying. Keeps X.
.proc within
        sta half
        lda _pl_dead
        bne @far
        lda _pr_xl,x
        sec
        sbc _fl_x
        tay
        lda _pr_xh,x
        sbc _fl_x+1
        jsr @test
        bcs @far
        lda _pr_yl,x
        sec
        sbc _fl_y
        tay
        lda _pr_yh,x
        sbc _fl_y+1
@test:  sta high                ; A:Y + half: 0 to 2 * half - 1
        tya
        clc
        adc half
        tay
        lda high
        adc #0
        bne @far
        tya
        lsr a
        cmp half
        rts
@far:   sec
        rts
.endproc

.proc _proj_draw
        ldx #N-1
@loop:  lda _pr_type,x
        bne @live
@next:  dex
        bpl @loop
        rts
@live:  stx pi
        ldy _pr_xl,x
        sty _g_x
        ldy _pr_xh,x
        sty _g_x+1
        ldy _pr_yl,x
        sty _g_y
        ldy _pr_yh,x
        sty _g_y+1
        cmp #BOMB
        jeq @bomb
        php
        cpy _pale_y+1           ; dark where the sky is pale
        bne :+
        lda _g_y
        cmp _pale_y
:       lda #1
        bcs :+
        asl a
:       sta _ov_role
        plp
        bcc @ours
        jsr _ov_dot2            ; theirs: thick dots
        ldx pi
        jmp @next
@ours:  jsr _ov_dot
        ldx pi                  ; and a quarter tick behind
        lda _pr_vxh,x
        jsr quarter
        clc
        adc _g_x
        sta _g_x
        tya
        adc _g_x+1
        sta _g_x+1
        lda _pr_vyh,x
        jsr quarter
        clc
        adc _g_y
        sta _g_y
        tya
        adc _g_y+1
        sta _g_y+1
        jsr _ov_dot
        ldx pi
        jmp @next

@bomb:  lda #1
        sta _ov_role
        lda _g_x
        sta bx
        lda _g_x+1
        sta bx+1
        lda _g_y
        sta by
        lda _g_y+1
        sta by+1
        lda _pr_vxh,x           ; steep: vy >= |vx|
        bpl :+
        eor #$FF
:       sta cnt
        lda _pr_vyh,x
        sec
        sbc cnt
        bvc :+
        eor #$80
:       tay                     ; Y >= 0: steep
        lda _pr_kind,x          ; types 1-3 are big
        beq @small
        cmp #4
        bcs @small
        tya
        bmi @flat
        lda #4
        bne @col
@flat:  lda #<-2                ; 5 pixels: 2 rows of 2 and the nose
        jsr @side
        lda #1
        jsr _ov_col
        lda #0
        jsr @side
        lda #1
        jsr _ov_col
        jmp @nose
@small: tya
        bmi @two
        lda #2
@col:   jsr _ov_col
        ldx pi
        jmp @next
@two:   jsr _ov_dot
@nose:  lda #2
        jsr @side
        jsr _ov_dot
        ldx pi
        jmp @next

@side:  ldy #0                  ; g_x, g_y = the bomb's place + A px
        cmp #$80
        bcc :+
        dey
        clc
:       adc bx
        sta _g_x
        tya
        adc bx+1
        sta _g_x+1
        lda by
        sta _g_y
        lda by+1
        sta _g_y+1
        rts
.endproc

; A = -(A >> 2), Y = its sign
.proc quarter
        cmp #$80
        ror a
        cmp #$80
        ror a
        eor #$FF
        clc
        adc #1
        ldy #0
        cmp #$80
        bcc :+
        dey
:       rts
.endproc
