;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; vehicles.s -- moves, finds and draws vehicles and trains (vehicles.h).
; Reference: host/vehicles_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _veh_tick, _veh_draw, _veh_dirty, _veh_clear, veh_test
        .exportzp veh_y
        .export _ve_n, _ve_xf, _ve_step, _ve_speed, _ve_kind, _ve_mode, _ve_lead
        .export _ve_ofl, _ve_ofh, _ve_r0l, _ve_r0h, _ve_r1l, _ve_r1h, _ve_drop
        .export _ve_al, _ve_ah, pi_at, pi_new
        .exportzp NPICS
        .import _un_flags, _un_xl, _un_xh, _un_yl, _un_yh, _un_w, _un_h
        .import _ground_y, _ground_type, _g_tick, _g_busy, _ov_smoke
        .import _cam_x, _in_late, so_stale
        .import _at_map, _at_row_lo, _at_row_hi, _band_rows
        .import ov_alloc, ov_stamp, ov_own, s40lo, s40hi
        .importzp ov_now, ov_before, ox, oy, backhi, mark, _g_x, _g_y

N       = 24
P       = 20                    ; pictures kept
NONE    = 255
LEFT    = $04
ALIVE   = $80
VEHICLE = 1
TRAIN   = 2
WHEELED = 4
NAVAL   = 8
SMOKES  = 16
WATER   = 3
OV      = 176
CHR     = $C800
MF      = $A000
BUDGET  = 3                     ; per tick: looking for a picture costs 1,
MAKING  = 2                     ; making it 2 more
NPICS   = P

.segment "ZPVARS": zeropage
veh_y:  .res 2                  ; for veh_test
vi:     .res 1
t:      .res 2
t2:     .res 2
lim:    .res 1
art:    .res 2                  ; also: bytes under a new picture
wp:     .res 2                  ; also: a row of the screen
gp:     .res 2
b:      .res 4
py:     .res 1
pxs:    .res 1
line:   .res 1
und:    .res 8                  ; the terrain under the cells
k:      .res 1
vcol:   .res 1
vrow:   .res 1
scol:   .res 1

.segment "PAGE2"
_ve_n:  .res 1
_ve_xf: .res N
_ve_step: .res N                ; 1/256 px per tick, 0 = stands
_ve_speed: .res N
_ve_kind: .res N
_ve_mode: .res N
_ve_lead: .res N
_ve_ofl: .res N
_ve_ofh: .res N
_ve_r0l: .res N
_ve_r0h: .res N
_ve_r1l: .res N
_ve_r1h: .res N
_ve_drop: .res N                ; height - 1
_ve_al: .res N                  ; its pictures
_ve_ah: .res N
.segment "BSS"
; what is drawn
ve_pic: .res N                  ; the picture below, or NONE
ve_kx:  .res N                  ; made for this x, y and flags
ve_ky:  .res N
ve_kf:  .res N                  ; $FF: must be made anew
ve_cl:  .res N                  ; char column (low byte) and row in the world
ve_row: .res N
ve_far: .res N                  ; 1: more than a screen away
ve_mark: .res N
ve_next: .res 1
budget: .res 1
todo:   .res 1
wide:   .res 1
rows:   .res 1
dark:   .res 1
used:   .res 8                  ; the picture has something in the cell
dummy:  .res 40                 ; the part of a row that is out of view

; finished pictures. On level ground the vehicles of a type share them:
; one is good for every vehicle with the same art at the same place within
; its characters over the same characters of the terrain.
pi_art: .res P
pi_at:  .res P                  ; dark | py << 2 | pxs, or NONE: no longer whole
pi_new: .res P                  ; the last frame that shows it
pi_und: .res 8*P                ; the terrain below
pi_code: .res 8*P               ; 2 rows of 4 characters, 0 = none

.segment "LOWBSS"
; the vehicle at a char column (its low 8 bits), + 1
veh_at: .res 256
; the shifted picture: 4 columns of 8 empty, 8 used, 8 empty lines
work:   .res 96

.segment "RODATA"
wlo:    .byte <work, <(work+24), <(work+48), <(work+72)
whi:    .byte >work, >(work+24), >(work+48), >(work+72)

.segment "CODE"

.segment "START"
.proc _veh_clear
        lda #0
        tax
:       sta veh_at,x
        inx
        bne :-
        ldx #95
:       sta work,x
        dex
        bpl :-
        ldx #N-1
:       sta ve_mark,x
        sta ve_far,x
        dex
        bpl :-
        sta ve_next
        ldx #P-1
:       sta pi_new,x
        dex
        bpl :-
        ldx #N-1
        lda #NONE
:       sta ve_pic,x
        dex
        bpl :-
        jmp drop_all
.endproc

.segment "CODE"
.segment "START"
.proc drop_all
        lda #NONE
        ldx #N-1
:       sta ve_kf,x
        dex
        bpl :-
        ldx #P-1
:       sta pi_at,x
        dex
        bpl :-
        rts
.endproc
.segment "CODE"

; void __fastcall__ veh_dirty(u16 col): the pictures there are out of date
.proc _veh_dirty
        sta t
        inc so_stale            ; and the soldiers' pictures
        ldx _ve_n
        beq @rts
@loop:  lda t
        sec                     ; X counts from 1
        sbc ve_cl-1,x
        cmp #4
        bcs @next
        lda #NONE
        sta ve_kf-1,x
        ldy ve_pic-1,x
        cpy #NONE
        beq @next
        sta pi_at,y
@next:  dex
        bne @loop
@rts:   rts
.endproc

; ------------------------------------------------------------- movement

.proc _veh_tick
        ldx #0
loop:   cpx _ve_n
        bcc :+
        rts
:       stx vi
        txa                     ; far from the view: every fourth tick
        eor _g_tick
        ldy ve_far,x
        beq :+
        and #3
        jne next
        txa
        eor _g_tick
:       and #7                  ; is it?
        bne :+
        lda _un_xh,x
        sec
        sbc _cam_x+1
        clc
        adc #1
        cmp #4
        lda #0
        rol a
        sta ve_far,x
:       lda _un_flags,x
        jpl still
        ldy _ve_lead,x
        bmi own
        lda _un_flags,y         ; coupled to a locomotive
        bpl halt
        and #LEFT
        sta t
        lda _un_flags,x
        and #<~LEFT
        ora t
        sta _un_flags,x
        lda _un_xl,y
        clc
        adc _ve_ofl,x
        sta _un_xl,x
        lda _un_xh,y
        adc _ve_ofh,x
        sta _un_xh,x
        lda _ve_step,y
        sta _ve_step,x
        jmp moved
halt:   lda #0
        sta _ve_step,x
        jeq still
own:    lda _ve_step,x
        jeq still
        ldy ve_far,x
        bne leap
        lda _un_flags,x
        and #LEFT
        bne left
        lda _ve_xf,x
        clc
        adc _ve_step,x
        sta _ve_xf,x
        bcc moved
        inc _un_xl,x
        bne moved
        inc _un_xh,x
        jmp moved
left:   lda _ve_xf,x
        sec
        sbc _ve_step,x
        sta _ve_xf,x
        bcs moved
        lda _un_xl,x
        bne :+
        dec _un_xh,x
:       dec _un_xl,x
        jmp moved
leap:   lda _ve_step,x          ; four steps at once
        asl a
        sta t
        lda #0
        rol a
        asl t
        rol a
        sta t+1
        lda _un_flags,x
        and #LEFT
        bne @left
        lda _ve_xf,x
        clc
        adc t
        sta _ve_xf,x
        lda _un_xl,x
        adc t+1
        sta _un_xl,x
        bcc still
        inc _un_xh,x
        jmp still
@left:  lda _ve_xf,x
        sec
        sbc t
        sta _ve_xf,x
        lda _un_xl,x
        sbc t+1
        sta _un_xl,x
        bcs still
        dec _un_xh,x
        jmp still
moved:  lda ve_far,x
        bne still
        txa                     ; follow the ground every fourth tick
        eor _g_tick
        and #3
        bne still
        jsr follow
        ldx vi
still:  lda #7                  ; think every eighth, far away every 16th
        ldy ve_far,x
        beq :+
        lda #15
:       sta t
        txa
        eor _g_tick
        and t
        bne next
        jsr think
next:   ldx vi
        inx
        jmp loop
.endproc

; y from the ground under its middle, and its place in veh_at
.proc follow
        lda _un_w,x
        lsr a
        clc
        adc _un_xl,x
        pha
        lda _un_xh,x
        adc #0
        tax
        pla
        jsr _ground_y
        stx t
        ldx vi
        sec
        sbc _ve_drop,x
        sta _un_yl,x
        lda t
        sbc #0
        sta _un_yh,x
        lda _un_flags,x         ; wrecks are not hit any more
        bmi :+
        rts
:       ; columns from 2 px left of it on
        lda _un_xl,x
        sec
        sbc #2
        tay
        lda _un_xh,x
        sbc #0
        sta t
        tya
        lsr t
        ror a
        lsr t
        ror a
        lsr t
        ror a
        cmp ve_mark,x
        beq same
        pha
        ldy ve_mark,x
        inx                     ; its own old marks go
        stx t
        ldx #4
wipe:   lda veh_at,y
        cmp t
        bne :+
        lda #0
        sta veh_at,y
:       iny
        dex
        bne wipe
        ldx vi
        pla
        sta ve_mark,x
same:   tay
        inx
        txa
        sta veh_at,y
        iny
        sta veh_at,y
        iny
        sta veh_at,y
        iny
        sta veh_at,y
        dex
        rts
.endproc

.proc think
        jsr follow
        lda _un_flags,x
        bpl @rts
        lda _ve_lead,x
        bpl @rts
        lda #0
        sta _ve_step,x
        lda _ve_mode,x
        beq @rts
        ; the end of its route?
        lda _un_flags,x
        and #LEFT
        bne @left
        lda _un_xl,x            ; x >= r1
        cmp _ve_r1l,x
        lda _un_xh,x
        sbc _ve_r1h,x
        bcc onward
        bcs @end
@left:  lda _ve_r0l,x           ; x <= r0
        cmp _un_xl,x
        lda _ve_r0h,x
        sbc _un_xh,x
        bcc onward
@end:   lda _ve_mode,x
        cmp #2
        beq @turn
        lda #0
        sta _ve_mode,x
@rts:   rts
@turn:  jsr flip
onward: jmp ahead
.endproc

.proc flip
        lda _un_flags,x
        eor #LEFT
        sta _un_flags,x
        rts
.endproc

.proc ahead
        lda _un_flags,x         ; just in front: x + w + 3 or x - 4
        and #LEFT
        bne @left
        lda _un_w,x
        clc
        adc #3
        adc _un_xl,x
        sta t2
        lda _un_xh,x
        adc #0
        jmp @front
@left:  lda _un_xl,x
        sec
        sbc #4
        sta t2
        lda _un_xh,x
        sbc #0
@front: sta t2+1
        tax
        lda t2
        jsr _ground_type
        ldx vi
        tay
        lda _ve_kind,x
        and #NAVAL
        beq @land
        cpy #WATER
        bne blocked
        lda #0
        sta t
        jmp traffic
@land:  cpy #WATER
        beq blocked
        lda t2
        ldx t2+1
        jsr _ground_y
        stx t+1                 ; the step there: < 0 is a rise
        ldx vi
        sec
        sbc _un_yl,x
        sta t
        lda t+1
        sbc _un_yh,x
        sta t+1
        lda t
        sec
        sbc _ve_drop,x
        sta t
        lda t+1
        sbc #0
        beq @plus               ; to -128..127
        cmp #$FF
        beq @minus
        cmp #$80
        lda #127
        bcc @store
        lda #$80
        bcs @store
@plus:  lda t
        bpl @store
        lda #127
        bne @store
@minus: lda t
        bmi @store
        lda #$80
@store: sta t                   ; its size:
        bpl :+
        eor #$FF
        clc
        adc #1
:       sta t+1
        lda _ve_kind,x
        lsr a
        lsr a                   ; TRAIN in carry
        bcs @train
        lsr a                   ; WHEELED
        bcs @wheels
        lda t                   ; tracks: all but steep rises
        bpl traffic
        cmp #<-9
        bcs traffic
        bcc blocked
@wheels:
        lda t+1
        cmp #5
        bcc traffic
        bcs blocked
@train: lda t+1
        cmp #3
        bcs blocked
        jmp go
.endproc

.proc blocked                   ; by a crater or the river
        lda _ve_mode,x
        cmp #2
        bne :+
        lda _ve_kind,x
        lsr a
        bcc :+
        jmp flip
:       rts
.endproc

; another vehicle close ahead that goes the same way?
.proc traffic
        lda _un_flags,x
        and #LEFT|ALIVE
        sta b
        lda _un_xl,x
        sta b+1
        lda _un_xh,x
        sta b+2
        lda _un_w,x
        clc
        adc #6
        sta b+3
        ldy _ve_n
loop:   dey
        bmi go
        lda _un_flags,y
        and #LEFT|ALIVE
        cmp b
        bne loop
        lda _ve_kind,y
        lsr a
        bcc loop
        lda b
        and #LEFT
        bne left
        lda _un_xl,y            ; 0 < its x - x < w + 6
        sec
        sbc b+1
        sta t2
        lda _un_xh,y
        sbc b+2
        bne loop
        lda t2
        beq loop
        cmp b+3
        bcs loop
        rts
left:   lda b+1                 ; 0 < x - its x < its w + 6
        sec
        sbc _un_xl,y
        sta t2
        lda b+2
        sbc _un_xh,y
        bne loop
        lda _un_w,y
        clc
        adc #5
        cmp t2
        bcc loop
        lda t2
        beq loop
        rts
.endproc

.proc go
        ldx vi
        lda _ve_speed,x
        ldy t                   ; half as fast up a steep slope
        bpl :+
        cpy #<-4
        bcs :+
        lsr a
:       sta _ve_step,x
        rts
.endproc

; A = 128 + the vehicle at g_x, veh_y (2 px wider than it looks), or 0
.proc veh_test
        lda _g_x+1
        sta t
        lda _g_x
        lsr t
        ror a
        lsr t
        ror a
        lsr t
        ror a
        tay
        ldx veh_at,y
        beq @none
        dex
        lda _un_flags,x
        bpl @none
        lda _g_x                ; carry clear: + 2
        clc
        adc #2
        tay
        lda _g_x+1
        adc #0
        sta t
        tya
        sec
        sbc _un_xl,x
        sta t2
        lda t
        sbc _un_xh,x
        bne @none
        lda _un_w,x
        clc
        adc #3
        cmp t2
        bcc @none
        lda veh_y
        adc #1                  ; carry is set
        tay
        lda veh_y+1
        adc #0
        sta t
        tya
        sec
        sbc _un_yl,x
        sta t2
        lda t
        sbc _un_yh,x
        bne @none
        lda _un_h,x
        clc
        adc #1
        cmp t2
        bcc @none
        txa
        ora #$80
        rts
@none:  lda #0
        rts
.endproc

; ------------------------------------------------------------- drawing

.proc _veh_draw
        lda _ve_n
        sta todo
        bne :+
        rts
:       lda #BUDGET
        ldx _g_busy             ; no new pictures in a costly tick, and
        bne @none               ; seldom when the game cannot keep up
        ldx _in_late
        beq :+
        lda _g_tick
        and #3
        beq :+
@none:  lda #0
:       and #BUDGET
        sta budget
        lda ox+1                ; the matrix's place, in characters
        sta t
        lda ox
        lsr t
        ror a
        lsr t
        ror a
        lsr t
        ror a
        sta vcol
        lda oy+1
        sta t
        lda oy
        lsr t
        ror a
        lsr t
        ror a
        lsr t
        ror a
        sta vrow
        ldx ve_next
loop:   cpx _ve_n
        bcc :+
        ldx #0
:       stx vi
        lda ve_far,x
        jne off
        lda _un_xl,x            ; in or near the view?
        sec
        sbc ox
        tay
        lda _un_xh,x
        sbc ox+1
        sta t
        tya
        clc
        adc #32
        tay
        lda t
        adc #0
        beq inx_
        cmp #1
        jne off
        cpy #<(312+32)
        jcs off
inx_:   lda _un_yl,x
        sec
        sbc oy
        tay
        lda _un_yh,x
        sbc oy+1
        sta t
        tya
        clc
        adc #16
        tay
        lda t
        adc #0
        bne off
        cpy #168+16
        bcs off
        lda _un_xl,x
        and #$FE
        cmp ve_kx,x
        bne redo
        lda _un_yl,x
        cmp ve_ky,x
        bne redo
        lda _un_flags,x
        and #ALIVE|LEFT
        cmp ve_kf,x
        beq put
redo:   lda budget
        beq put
        dec budget
        jsr place
        ldx vi
put:    ldy ve_pic,x
        cpy #NONE
        beq next
        jsr stamp
        ldx vi
        lda _ve_kind,x
        and #SMOKES
        beq next
        lda _ve_step,x
        beq next
        jsr plume
        ldx vi
        jmp next
off:    lda #NONE
        sta ve_pic,x
        sta ve_kf,x
next:   inx
        dec todo
        jne loop
        rts
.endproc

.proc plume                     ; over the chimney at its front end
        lda _un_flags,x
        bpl @rts
        and #LEFT
        beq :+
        lda #4
        bne @at
:       lda _un_w,x
        sec
        sbc #5
@at:    clc
        adc _un_xl,x
        sta _g_x
        lda _un_xh,x
        adc #0
        sta _g_x+1
        lda _un_yl,x
        sec
        sbc #4
        sta _g_y
        lda _un_yh,x
        sbc #0
        sta _g_y+1
        jmp _ov_smoke
@rts:   rts
.endproc

; its characters into the back buffer; they stay in use
.macro CELL c, n
        .local none
        ldy k
        ldx pi_code+n*P,y
        beq none
        lda ov_now
        sta ov_stamp-OV,x
        lda scol
        .if c > 0
        clc
        adc #c
        .endif
        cmp #39
        bcs none
        tay
        txa
        sta (wp),y
none:
.endmacro

.proc stamp
        sty k
        lda ov_now
        sta pi_new,y
        lda ve_cl,x
        sec
        sbc vcol
        sta scol
        lda ve_row,x
        sec
        sbc vrow
        sta line
        jsr rowat
        CELL 0, 0
        CELL 1, 1
        CELL 2, 2
        CELL 3, 3
        inc line
        lda line
        jsr rowat
        CELL 0, 4
        CELL 1, 5
        CELL 2, 6
        CELL 3, 7
        rts
rowat:  cmp #21
        bcs out
        tay
        lda s40lo,y
        sta wp
        lda s40hi,y
        ora backhi
        sta wp+1
        sta (mark),y
        rts
out:    lda #<dummy
        sta wp
        lda #>dummy
        sta wp+1
        rts
.endproc

; finds or makes the picture for vehicle X where it is now
.proc place
        lda _un_flags,x
        and #ALIVE
        eor #ALIVE
        sta dark                ; a wreck
        lda _un_yl,x
        and #7
        sta py
        asl a
        asl a
        sta t
        lda _un_xl,x
        lsr a
        and #3
        sta pxs
        ora t
        ora dark
        sta b                   ; pi_at
        lda _un_flags,x
        and #LEFT
        beq :+
        lda #24
:       clc
        adc _ve_al,x
        sta art
        sta b+1                 ; pi_art
        lda _ve_ah,x
        adc #0
        sta art+1
        lda _un_w,x             ; columns: (pxs + w / 2 + 3) / 4
        lsr a
        sec
        adc pxs
        adc #2
        lsr a
        lsr a
        sta wide
        lda _un_h,x             ; the last char row
        clc
        adc py
        cmp #9
        lda #0
        rol a
        sta rows

        lda _un_xh,x            ; the map there
        sta t
        lda _un_xl,x
        lsr t
        ror a
        lsr t
        ror a
        lsr t
        ror a
        sta b+2                 ; ve_cl
        clc
        adc _at_map
        sta wp
        lda t
        adc _at_map+1
        sta wp+1
        lda _un_yh,x
        sta t
        lda _un_yl,x
        lsr t
        ror a
        lsr t
        ror a
        lsr t
        ror a
        sta b+3                 ; ve_row
        sec
        sbc MF+2                ; the first row of the band
        ldx #0
        jsr row
        ldx #4
        lda rows
        beq empty
        lda b+3
        sec
        sbc MF+2
        clc
        adc #1
        jsr row
        jmp search
empty:  lda #0
        sta und+4
        sta und+5
        sta und+6
        sta und+7

search: ldx #P-1
@loop:  lda pi_at,x
        cmp b
        bne @next
        lda pi_art,x
        cmp b+1
        bne @next
        .repeat 8, I
        lda pi_und+I*P,x
        cmp und+I
        bne @next
        .endrepeat
        jmp found
@next:  dex
        bpl @loop

        lda budget              ; a new one
        cmp #MAKING
        bcc keep
        ldx #P-1
freel:  lda pi_new,x
        cmp ov_before
        bcc take
        dex
        bpl freel
keep:   rts                     ; the old one stays a little longer
take:   lda #0
        sta budget
        stx k
        lda b
        sta pi_at,x
        lda b+1
        sta pi_art,x
        .repeat 8, I
        lda und+I
        sta pi_und+I*P,x
        .endrepeat
        lda b+2                 ; render needs b
        pha
        lda b+3
        pha
        jsr render
        pla
        sta b+3
        pla
        sta b+2
        ldx vi                  ; the next one is first in the next tick
        inx
        stx ve_next
        ldx k

found:  txa
        ldx vi
        sta ve_pic,x
        lda b+2
        sta ve_cl,x
        lda b+3
        sta ve_row,x
        lda _un_xl,x
        and #$FE
        sta ve_kx,x
        lda _un_yl,x
        sta ve_ky,x
        lda _un_flags,x
        and #ALIVE|LEFT
        sta ve_kf,x
        rts

; und+X.. = the characters in row A of the band
row:    bmi @sky
        cmp _band_rows
        bcs @deep
        tay
        lda _at_row_lo,y
        sta t2
        lda _at_row_hi,y
        sta t2+1
        lda #0
        sta line
@col:   ldy line
        cpy wide
        bcs @fill
        lda (wp),y
        tay
        lda (t2),y
        sta und,x
        inx
        inc line
        bne @col
@fill:  lda #0
@rest:  cpy #4
        bcs @rts
        sta und,x
        inx
        iny
        bne @rest
@rts:   rts
@deep:  lda MF+6
        bne @all
@sky:   lda #0
@all:   ldy #0
@set:   cpy wide
        bcc :+
        lda #0
:       sta und,x
        inx
        iny
        cpy #4
        bne @set
        rts
.endproc

.macro SOLID c                  ; every pixel -> role 1
        lda b+c
        lsr a
        ora b+c
        and #$55
        sta b+c
.endmacro

.macro LINK c                   ; dark and light in turn: they lie still
        lda work+8+c*24,x       ; on the ground while the tank rolls over
        and #$11
        sta t
        lda work+8+c*24,x
        and #$44
        asl t
        ora t
        sta work+8+c*24,x
.endmacro

; the characters of picture k
.proc render
        ldx #7
        lda #0
:       sta used,x
        dex
        bpl :-
        sta line
        lda #8                  ; lines in the upper cells
        sec
        sbc py
        sta lim
        ldx vi
        lda _ve_kind,x
        eor #VEHICLE
        ora dark
        sta gp                  ; 0: a tank with tracks
        lda _ve_drop,x
        sta gp+1

        ldy #0                  ; the art, shifted, into work
@line:  lda (art),y
        iny
        sta b
        lda (art),y
        iny
        sta b+1
        lda (art),y
        iny
        sta b+2
        lda dark
        beq @alive
@solid: SOLID 0
        SOLID 1
        SOLID 2
        jmp @shift
@alive: lda gp
        bne @shift
        lda line
        cmp gp+1
        beq @solid
@shift: lda #0
        sta b+3
        ldx pxs
        beq @put
        cpx #3
        beq @left
:       lsr b
        ror b+1
        ror b+2
        ror b+3
        lsr b
        ror b+1
        ror b+2
        ror b+3
        dex
        bne :-
        beq @put
@left:  asl b+2                 ; 3 right = 1 left and a byte right
        rol b+1
        rol b
        rol b+3
        asl b+2
        rol b+1
        rol b
        rol b+3
        ldx b+3
        lda b+2
        sta b+3
        lda b+1
        sta b+2
        lda b
        sta b+1
        stx b
@put:   ldx line
        cpx lim
        bcs @low
        .repeat 4, I
        lda b+I
        sta work+8+I*24,x
        ora used+I
        sta used+I
        .endrepeat
        jmp @nextl
@low:   .repeat 4, I
        lda b+I
        sta work+8+I*24,x
        ora used+4+I
        sta used+4+I
        .endrepeat
@nextl: inx
        stx line
        dex
        cpx gp+1
        jne @line
        lda gp
        bne @clear
        LINK 0
        LINK 1
        LINK 2
        LINK 3
@clear: inx                     ; the lines below it
        cpx #8
        bcs cells
        lda #0
        sta work+8,x
        sta work+32,x
        sta work+56,x
        sta work+80,x
        beq @clear

cells:  lda #0
        sta line
cell:   ldy line
        lda used,y
        bne @full
@empty: lda #0
        jmp @code
@full:  jsr ov_alloc
        bcs @empty
        lda k                   ; it belongs to this picture
        adc #1
        sta ov_own,x
        txa
        adc #OV
        pha
        sta gp                  ; its glyph
        lda #0
        asl gp
        rol a
        asl gp
        rol a
        asl gp
        rol a
        ora #>CHR
        sta gp+1
        lda line                ; its lines in work
        and #3
        tax
        lda line
        and #4                  ; + 8 - py, second row + 16 - py
        asl a
        adc #8
        sec
        sbc py
        clc
        adc wlo,x
        sta wp
        lda whi,x
        adc #0
        sta wp+1
        ldx line
        lda und,x
        jsr compose
        pla
@code:  ldx line
        ldy koff,x              ; pi_code[line * P + k]
        sty t
        pha
        tya
        clc
        adc k
        tax
        pla
        sta pi_code,x
        inc line
        lda line
        cmp #8
        bne cell
        rts
koff:   .repeat 8, I
        .byte I*P
        .endrepeat
.endproc

; the glyph gp = the lines at wp over char A
.proc compose
        ldy #7
        tax
        bne under
:       lda (wp),y
        sta (gp),y
        dey
        bpl :-
        rts
under:  sta art
        lda #0
        asl art
        rol a
        asl art
        rol a
        asl art
        rol a
        ora #>CHR
        sta art+1
mix:    lda (wp),y
        bne :+
        lda (art),y
        sta (gp),y
        dey
        bpl mix
        rts
:       sta t
        lsr a
        ora t
        and #$55
        sta t+1
        asl a
        ora t+1
        eor #$FF
        and (art),y
        ora t
        sta (gp),y
        dey
        bpl mix
        rts
.endproc
