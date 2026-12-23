;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; men.s -- soldiers (men64.h). Reference: host/men_host.c for what they do,
; host/units_host.c for the drawing: 2 px wide, 5 px tall, with a rifle or
; a second leg.

        .setcpu "6502"
        .macpack longbranch
        .export _men_start, _pl_men
        .export _men_draw, _men_tick, _men_blast, _men_ready
        .export _so_n, _so_xl, _so_xh, _so_y, _so_st, _so_gun, _so_off, _so_t
        .import _ov_dot, _ov_col, _rng, _rng_to, _near_dist, _fx_dust, _rifle_fire
        .import _ground_y, _ground_type, _world_w, _sfx_at
        .import _pl_dead, _pl_dive, _pl_score, _snd_wail, _g_tick
        .import _fl_x, _fl_y, _gn_unit, _gn_x, _gn_first, _un_flags
        .import ov_stamp, ov_own, s40lo, s40hi
        .export so_c0, so_c1, so_c2, so_stale, low
        .importzp ov_now, ox, oy, backhi, mark
        .importzp _g_x, _g_y, _view_x, _ov_role, _nd_x, _nd_y

SFX_DIE = 14                    ; sound64.h
IDLE    = 0                     ; so_st, low bits
WALK    = 1
AIM     = 2
PANIC   = 3
DEAD    = 4
SCARED  = $40                   ; panic begins at his next turn
LEFT    = $80
NONE    = 255
N       = 48
N_BANGS = 6
OV      = 176                   ; overlay.h
RANGE   = 170
HEIGHT  = 130

.segment "ZPVARS": zeropage
man:    .res 1
st:     .res 1                  ; his state
mx:     .res 2
dx:     .res 2                  ; the aircraft from here
tmp:    .res 2
cell    = mx                    ; for men_draw: the screen row above his feet
row     = dx
col     = dx+1
whole   = st                    ; how many cells, if all of him is in them

.segment "BSS"
_pl_men: .res 2                 ; killed

.segment "FLIGHT"               ; the menu overwrites these
_so_n:  .res 1
_so_xl: .res N
_so_xh: .res N
_so_y:  .res N
_so_st: .res N
_so_gun: .res N
_so_off: .res N
_so_t:  .res N
ba_xl:  .res N_BANGS            ; the last blasts and bullets
ba_xh:  .res N_BANGS
ba_yl:  .res N_BANGS
ba_yh:  .res N_BANGS
ba_r:   .res N_BANGS
ba_left: .res N_BANGS           ; ticks, 0: over
ba_nxt: .res 1
bangs:  .res 1                  ; any
isfar:  .res 1                  ; 1: more than 255 px, or none
alt:    .res 2                  ; the aircraft above him
so_c0:  .res N                  ; his picture: the characters at his feet and
so_c1:  .res N                  ; head, or 0
so_b0:  .res N                  ; what was there before
so_b1:  .res N
so_kx:  .res N                  ; for this place and state
so_ks:  .res N
so_stale: .res 1
tmp2:   .res 1
under2: .res 1                  ; what was there beside him
at2:    .res 1                  ; and where, or 0

.segment "PAGE1"                ; never cleared: they count when so_c0 is not 0
so_c2:  .res N                  ; the character beside him, or 0: the rifle
so_b2:  .res N
so_at2: .res N                  ; its place from so_c1's

.segment "CODE"

.segment "START"
; void men_start(void): from the mission file (tools/mkmission.py)
.proc _men_start
        lda $A044               ; MF_MEN
        sta tmp
        lda $A045
        clc
        adc #$A0
        sta tmp+1
        lda $A043               ; MF_NMEN
        sta _so_n
        lda #0
        sta man
@loop:  ldx man
        cpx _so_n
        jcs forget
        ldy #0
        lda (tmp),y
        sta _so_xl,x
        iny
        lda (tmp),y
        sta _so_xh,x
        iny
        lda (tmp),y
        sta _so_gun,x
        lda tmp
        clc
        adc #3
        sta tmp
        bcc :+
        inc tmp+1
:       ldy _so_xl,x
        lda _so_xh,x
        tax
        tya
        jsr _ground_y
        sec
        sbc #1
        ldx man
        sta _so_y,x
        lda #0
        sta _so_off,x
        jsr _rng
        and #LEFT
        ldx man
        sta _so_st,x
        lda #16
        jsr _rng_to
        clc
        adc #8
        ldx man
        sta _so_t,x
        inc man
        bne @loop
forget: jmp men_forget
.endproc

.segment "CODE"

; void __fastcall__ men_blast(u8 r), at g_x, g_y
.proc _men_blast
        ldx ba_nxt
        sta ba_r,x
        lda _g_x
        sta ba_xl,x
        lda _g_x+1
        sta ba_xh,x
        lda _g_y
        sta ba_yl,x
        lda _g_y+1
        sta ba_yh,x
        lda #4
        sta ba_left,x
        sta bangs
        inx
        cpx #N_BANGS
        bne :+
        ldx #0
:       stx ba_nxt
        rts
.endproc

; void men_tick(void)
.proc _men_tick
        lda _g_tick
        and #3
        sta man
loop:   ldx man
        cpx _so_n
        bcs over
        jsr act
        lda man
        clc
        adc #4
        sta man
        bne loop
over:   lda bangs
        beq out
        ldy #0
        ldx #N_BANGS-1
age:    lda ba_left,x
        beq next
        dec ba_left,x
        beq next
        iny
next:   dex
        bpl age
        sty bangs
out:    rts
.endproc

; soldier X
.proc act
        lda _so_st,x
        and #7
        cmp #DEAD
        beq out
        sta st
        lda _so_xl,x
        sta mx
        lda _so_xh,x
        sta mx+1
        lda bangs
        beq alive
        jsr bang
        bcs out
        ldx man
alive:  lda _pl_dead
        bne far
        lda _fl_x
        sec
        sbc mx
        sta dx
        lda _fl_x+1
        sbc mx+1
        sta dx+1
        beq near
        cmp #$FF
        bne far
        lda dx
        bne near
far:    lda st
        beq out
        ldy #1
        cmp #AIM
        bne both
        lda #IDLE
        jmp state
out:    rts
near:   ldy #0
both:   sty isfar
        lda _so_y,x
        sec
        sbc _fl_y
        sta alt
        lda #3                  ; 768
        sbc _fl_y+1
        sta alt+1

        ldy _so_gun,x
        cpy #NONE
        beq nerves
        lda _gn_unit,y
        tay
        lda _un_flags,y
        bmi nerves
        lda #NONE               ; the gun is gone: a rifleman now
        sta _so_gun,x
        lda #0
        sta _so_off,x

nerves: lda st                  ; the siren of a diving Stuka
        cmp #PANIC
        beq calm
        lda isfar
        bne calm
        lda _pl_dive
        bmi calm
        cmp #41
        bcc calm
        lda alt+1
        bmi calm
        ora alt
        beq calm
        lda _snd_wail+1         ; above 512
        cmp #2
        bcc calm
        bne :+
        lda _snd_wail
        beq calm
:       lda _snd_wail           ; more often than wail / 32 + wail / 128
        asl a
        lda _snd_wail+1
        rol a
        sta tmp
        lda _snd_wail
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a
        sta tmp+1
        lda _snd_wail+1
        asl a
        asl a
        asl a
        ora tmp+1
        clc
        adc tmp
        sta tmp
        jsr _rng
        ldx man
        cmp tmp
        bcs calm
        lda _so_st,x
        ora #SCARED
        sta _so_st,x

calm:   lda _so_st,x
        and #SCARED
        beq steady
        lda #PANIC
        jsr state
        lda #22
        jsr _rng_to
        clc
        adc #15
        ldx man
        sta _so_t,x
        lda isfar               ; away from the aircraft
        jne right
        lda dx+1
        jmi right
        ora dx
        jeq right
        jmp left

steady: lda st
        cmp #PANIC
        bne duty
        lda _so_t,x
        lsr a
        lda #4
        bcc :+
        lda #6
:       jsr step
        bcs :+
        lda _so_st,x
        eor #LEFT
        sta _so_st,x
:       dec _so_t,x
        bne out2
        lda #8
        sta _so_t,x
        lda _so_gun,x
        cmp #NONE
        bne :+
        lda #0
        sta _so_off,x
:       lda #WALK
        jmp state

duty:   lda _so_gun,x
        cmp #NONE
        beq rifle
        lda _so_off,x
        beq post
        php                     ; back to the gun
        jsr right
        plp
        bmi :+
        jsr left
:       lda _so_off,x
        ldy #2
        cmp #1
        beq :+
        cmp #255
        beq :+
        ldy #4
:       tya
        jsr step
        lda #IDLE
        bcc :+
        lda #WALK
:       jmp state
post:   ldy #IDLE               ; serve it
        lda isfar
        bne :+
        lda alt+1
        bmi :+
        ora alt
        beq :+
        ldy #AIM
:       tya
        jsr state
        lda _so_gun,x
        asl a
        tay
        lda _gn_x,y             ; looking to it
        cmp mx
        lda _gn_x+1,y
        sbc mx+1
        bcc left
right:  lda _so_st,x
        and #7
        sta _so_st,x
out2:   rts
left:   lda _so_st,x
        ora #LEFT
        sta _so_st,x
        rts

rifle:  lda isfar
        bne wander
        lda alt+1
        bne wander
        lda alt
        cmp #5
        bcc wander
        cmp #HEIGHT
        bcs wander
        lda dx+1
        bmi behind
        lda dx
        cmp #RANGE
        bcs wander
        jsr right
        jmp shoot
behind: lda dx
        cmp #<(1-RANGE)
        bcc wander
        jsr left
shoot:  lda #AIM
        jsr state
        dec _so_t,x
        bne out2
        lda mx
        sta _g_x
        lda mx+1
        sta _g_x+1
        lda _so_y,x             ; + 764
        clc
        adc #<764
        sta _g_y
        lda #>764
        adc #0
        sta _g_y+1
        jsr _rifle_fire
        lda #9
        jsr _rng_to
        clc
        adc #8
        ldx man
        sta _so_t,x
        rts

wander: lda st
        cmp #WALK
        bne idle
        lda _so_off,x
        sta tmp
        lda #2
        jsr step
        bcc stop
        lda tmp
        clc
        adc #15
        cmp #31
        bcs stop
        jsr _rng
        ldx man
        cmp #10
        bcs out3
stop:   lda #IDLE
state:  ldx man                 ; he is now in state A
        sta tmp
        lda _so_st,x
        and #LEFT
        ora tmp
        sta _so_st,x
out3:   rts
idle:   jsr stop
        jsr _rng
        ldx man
        cmp #7
        bcs out3
        sta tmp+1
        lda #WALK
        jsr state
        lda _so_off,x           ; more than 10 px away: back
        clc
        adc #5
        jmi right
        cmp #11
        jcs left
        lsr tmp+1
        jcs left
        jmp right
.endproc

; carry set: a blast has killed him
.proc bang
        ldx #N_BANGS-1
loop:   lda ba_left,x
        bne live
next:   dex
        bpl loop
        clc
        rts
live:   lda mx
        sec
        sbc ba_xl,x
        sta _nd_x
        lda mx+1
        sbc ba_xh,x
        sta _nd_x+1
        beq :+
        cmp #$FF
        bne next                ; more than 255 px
:       stx tmp
        ldy man
        lda _so_y,y             ; + 766 = $2FE
        clc
        adc #$FE
        tay
        lda #2
        adc #0
        sta tmp+1
        tya
        sec
        sbc ba_yl,x
        sta _nd_y
        lda tmp+1
        sbc ba_yh,x
        sta _nd_y+1
        jsr _near_dist
        sta tmp+1
        ldx tmp
        lda ba_r,x
        clc
        adc #2
        cmp tmp+1
        bcs dead
        lda ba_r,x
        cmp #8
        bcc next
        asl a
        asl a
        adc #20
        cmp tmp+1
        bcc next
        ldy man
        lda _so_st,y
        and #LEFT
        ora #PANIC+SCARED
        sta _so_st,y
        bne next
dead:   lda mx
        sta _g_x
        lda mx+1
        sta _g_x+1
        ldx man
        lda _so_st,x
        and #LEFT
        ora #DEAD
        sta _so_st,x
        lda _so_y,x
        clc
        adc #$FE
        sta _g_y
        lda #2
        adc #0
        sta _g_y+1
        jsr _fx_dust
        lda #SFX_DIE
        jsr _sfx_at
        lda _pl_score
        clc
        adc #2
        sta _pl_score
        bcc :+
        inc _pl_score+1
:       inc _pl_men
        bne :+
        inc _pl_men+1
:       sec
        rts
.endproc

; A px to the side he looks to. Carry clear: a river or a steep bank stops
; him. Returns X = man.
.proc step
        ldx man
        ldy _so_st,x
        bmi left
        pha
        clc
        adc mx
        sta _nd_x
        lda mx+1
        adc #0
        sta _nd_x+1
        lda _nd_x               ; and 4 px further
        clc
        adc #4
        tay
        lda _nd_x+1
        adc #0
        tax
        tya
        jmp both
left:   pha
        sta _nd_y
        lda mx
        sec
        sbc _nd_y
        sta _nd_x
        lda mx+1
        sbc #0
        sta _nd_x+1
        lda _nd_x
        sec
        sbc #4
        tay
        lda _nd_x+1
        sbc #0
        tax
        tya
both:   sta _nd_y
        stx _nd_y+1
        lda _nd_x+1             ; 8 to world_w - 8
        bne :+
        lda _nd_x
        cmp #8
        bcc no
:       lda _nd_x
        clc
        adc #7
        tay
        lda _nd_x+1
        adc #0
        tax
        cpy _world_w
        sbc _world_w+1
        bcs no
        lda _nd_y
        ldx _nd_y+1
        jsr _ground_type
        and #7
        cmp #3
        beq no
        lda _nd_x
        ldx _nd_x+1
        jsr _ground_y           ; - 769
        clc
        adc #<(65536-769)
        sta _nd_y
        txa
        adc #>(65536-769)
        sta _nd_y+1
        ldx man
        lda _nd_y               ; above his feet - 4?
        clc
        adc #4
        tay
        lda _nd_y+1
        adc #0
        sta _nd_y+1
        tya
        cmp _so_y,x
        lda _nd_y+1
        sbc #0
        bmi no
        lda _nd_y
        sta _so_y,x
        lda _nd_x
        sta _so_xl,x
        lda _nd_x+1
        sta _so_xh,x
        pla
        lsr a
        ldy _so_st,x
        bpl :+
        eor #$FF
        clc
        adc #1
:       clc
        adc _so_off,x
        sta _so_off,x
        sec
        rts
no:     pla
        ldx man
        clc
        rts
.endproc

; u8 __fastcall__ men_ready(u8 gun)
.proc _men_ready
        sta tmp
        tay
        ldx _gn_first,y
        ldy #0
loop:   cpx _so_n
        bcs out
        lda _so_gun,x
        cmp tmp
        bne out
        lda _so_st,x
        and #7
        cmp #PANIC
        bcs next
        lda _so_off,x           ; at most 2 px away
        clc
        adc #1
        cmp #3
        bcs next
        iny
next:   inx
        bne loop
out:    tya
        ldx #0
        rts
.endproc

; carry clear: character A is the ground, or a kept picture of another
; soldier: his neighbour's is then kept with that below it
.proc clean
        cmp #OV
        bcc @rts
        tay
        lda ov_own-OV,y
        eor #$80
        asl a
@rts:   rts
.endproc

; carry set: the view reaches down to 768, where soldiers and guns begin
.proc low
        lda oy
        cmp #<(768-168+1)
        lda oy+1
        sbc #>(768-168+1)
        rts
.endproc

; the ground has changed: all pictures anew
.proc men_forget
        ldx #N-1
        lda #0
        sta so_stale
:       sta so_c0,x
        dex
        bpl :-
        rts
.endproc

; void men_draw(void). The pictures of those who stand still are kept: up to
; three characters each, with ov_own = $80 + his number. Such a character is
; never drawn into; when ov_alloc() gives it away, so_c0 becomes 0.
.proc _men_draw
        lda so_stale
        beq :+
        jsr men_forget
:       jsr low
        bcs :+
        rts
:       lda #1                  ; OV_DARK
        sta _ov_role
        lda #0
        sec
        sbc _view_x+1
        sta near+1
        ldx #0
        cpx _so_n
        bcc loop
        rts
loop:   lda _so_xh,x            ; roughly in the view? The carry is clear
near:   adc #0                  ; minus the view's
        cmp #3
        bcs next
        lda _so_xl,x            ; exactly?
        sec
        sbc _view_x
        tay
        lda _so_xh,x
        sbc _view_x+1
        beq shown
        cmp #1
        bne next
        cpy #<320
        bcc shown
next:   inx
        cpx _so_n
        bcc loop
        rts

shown:  stx man
        lda _so_y,x
        sec
        sbc oy
        tay
        lda #0
        sta whole
        lda #3                  ; 768
        sbc oy+1
        bne @off
        cpy #172                ; at least his head
        bcc :+
@off:   jmp next
:       cpy #168
        jcs plain
        cpy #8                  ; the row above is needed, too
        jcc plain
        tya
        lsr a
        lsr a
        lsr a
        sta row
        tay
        lda s40lo-1,y
        sta cell
        lda s40hi-1,y
        ora backhi
        sta cell+1
        lda _so_xl,x
        sec
        sbc ox
        tay
        lda _so_xh,x
        sbc ox+1
        beq :+
        cpy #<312
        jcs plain
:       lsr a
        tya
        ror a
        lsr a
        lsr a
        sta col

        ; his last picture, if he and the ground are as they were
        lda so_c0,x
        beq fresh
        lda so_kx,x
        cmp _so_xl,x
        bne fresh
        lda so_ks,x
        cmp _so_st,x
        bne fresh
        lda col
        clc
        adc #40
        tay
        lda (cell),y
        cmp so_b0,x
        bne fresh
        lda so_c2,x             ; the end of his rifle
        beq :+
        lda col
        clc
        adc so_at2,x
        tay
        lda (cell),y
        cmp so_b2,x
        bne fresh
:       lda so_c1,x
        beq @side
        ldy col
        lda (cell),y
        cmp so_b1,x
        bne fresh
        lda so_c1,x
        sta (cell),y
        tay
        lda ov_now
        sta ov_stamp-OV,y
        ldy row
        dey
        sta (mark),y
@side:  lda so_c2,x             ; in one of these two rows
        beq one
        lda col
        clc
        adc so_at2,x
        tay
        lda so_c2,x
        sta (cell),y
        tay
        lda ov_now
        sta ov_stamp-OV,y
one:    lda col
        clc
        adc #40
        tay
        lda so_c0,x
        sta (cell),y
        tay
        lda ov_now
        sta ov_stamp-OV,y
        ldy row
        sta (mark),y
        jmp next

fresh:  lda #0
        sta so_c0,x
        sta at2
        lda col                 ; what is there now
        clc
        adc #40
        tay
        lda (cell),y
        sta tmp
        jsr clean
        jcs plain
        inc whole
        lda _so_st,x
        and #7
        cmp #DEAD
        beq plain
        lda _so_y,x
        and #7
        cmp #4
        bcs plain
        inc whole               ; his head is in the cell above
        ldy col
        lda (cell),y
        sta tmp+1
        jsr clean
        bcc plain
        lda #0
        sta whole

plain:  lda _so_xl,x
        sta _g_x
        lda _so_xh,x
        sta _g_x+1
        lda _so_y,x
        sta _g_y
        lda #3
        sta _g_y+1
        lda _so_st,x
        and #7
        cmp #DEAD
        jeq dead
        lda #4
        jsr _ov_col
        ldx man
        lda _so_st,x
        and #7
        jeq keep                ; he stands
        cmp #AIM
        beq rifle
        lda _g_x                ; every other step
        and #2
        jeq keep
        lda _so_y,x
        sta _g_y
        lda #3
        sta _g_y+1
        lda _so_st,x
        eor #$80
        jmp side
rifle:  lda _g_y                ; ov_col left it 4 px up
        clc
        adc #1
        sta _g_y
        bcc :+
        inc _g_y+1
:       lda _so_st,x
side:   bmi left
right:  lda _g_x
        clc
        adc #2
        sta _g_x
        bcc dot
        inc _g_x+1
        bcs dot
left:   lda _g_x
        sec
        sbc #2
        sta _g_x
        bcs dot
        dec _g_x+1
dot:    ldx man
        lda whole
        beq draw
        lda _g_x
        eor _so_xl,x
        and #$F8
        beq draw
        ldy #1                  ; in the next cell: to the right or left,
        lda _g_x
        and #4
        beq :+
        ldy #<-1
:       lda _g_y                ; beside his head or his feet
        eor _so_y,x
        and #$F8
        cmp #1
        tya
        bcs :+
        adc #40
:       sta at2
        clc
        adc col
        tay
        lda (cell),y
        sta under2
        jsr clean
        bcc draw
        lda #0
        sta at2
        sta whole
draw:   jsr _ov_dot
        ldx man
        bcc keep
        lda at2                 ; nothing drawn there
        beq keep
        lda #0
        sta whole

keep:   lda whole               ; to use it again
        beq @next
        lda col
        clc
        adc #40
        tay
        lda (cell),y
        cmp #OV
        bcc @next
        sta tmp2
        lda #0
        sta so_c1,x
        sta so_c2,x
        lda whole
        lsr a
        bcs :+
        ldy col
        lda (cell),y
        cmp #OV
        bcc @next
        sta so_c1,x
        tay
        txa
        ora #$80
        sta ov_own-OV,y
        lda tmp+1
        sta so_b1,x
:       lda at2
        beq :+
        sta so_at2,x
        clc
        adc col
        tay
        lda (cell),y
        sta so_c2,x
        tay
        txa
        ora #$80
        sta ov_own-OV,y
        lda under2
        sta so_b2,x
:       ldy tmp2
        tya
        sta so_c0,x
        txa
        ora #$80
        sta ov_own-OV,y
        lda tmp
        sta so_b0,x
        lda _so_xl,x
        sta so_kx,x
        lda _so_st,x
        sta so_ks,x
@next:  jmp next
dead:   jsr _ov_dot
        jmp right
.endproc
