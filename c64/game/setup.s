;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; setup.s -- what a mission's start finds out about the file and puts into
; video memory. It runs once per mission, so it is short rather than fast; all
; variables are 0 before it (flow_ready in game/disk.s).
; References: view_start(), view_fade(): host/view_host.c; ground_start(),
; ground_slope(): host/ground_host.c; fx_start(): host/effects_host.c;
; aa_start(): host/aa_host.c

        .setcpu "6502"
        .export _view_start, _view_fade, _view_dark, _pale_y
        .export _trans_n, _trans_lo, _trans_hi, _trans_21, _trans_22, _trans_23
        .export _ground_start, _ground_slope, _world_w, _band_y, _band_rows
        .export _at_map, _at_chars, _at_flags, _at_height_lo, _at_height_hi
        .export _at_row_lo, _at_row_hi
        .export _fx_start, _aa_start
        .import _view_tables, _ground_y, _dust_start, _ov_start, _map_lo, _map_hi
        .import _fx_frames, _fx_smoke, _fx_flag, _flag_x, _flag_y
        .import _opt_aa, _gn_n, _gn_unit, _gn_first, _gn_aim, _gn_burst, _gn_kind
        .import _gn_crew, _gn_x, _gn_y, _gn_time, _aa_mount, _aa_burst
        .import _ve_n, _un_n, _un_type, _un_flags, _un_w, _un_h
        .import _un_xl, _un_xh, _un_yl, _un_yh, _so_n, _so_gun
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

MISSION = $A000                 ; mission64.h
NCOLS   = MISSION+1
BAND_TOP = MISSION+2
BAND_ROWS = MISSION+3
WIDTH   = MISSION+4
CLOUD_COL = 8
GROUND_COL = 10
SURFACE = MISSION+12
NBANDS  = MISSION+13
ZONE_Y  = MISSION+14
HOME_X1 = MISSION+20
MAP     = MISSION+22
CHARS   = MISSION+24
COLS    = MISSION+26
HEIGHTS = MISSION+28
FLAGS   = MISSION+30
NCHARS  = MISSION+36
BANDS   = MISSION+38

MAX_TRANS = 9                   ; view.h
SCREEN_A = $C000
SCREEN_B = $C400
FIELD   = $C800                 ; the playfield's characters
COLOURS = $D800
PANEL   = 21*40                 ; where the panel begins in a screen
SMOKE   = 116                   ; its first character
FRAMES  = $F000                 ; explosions; sprite pointers from 192 on
FLAG    = $F780
GUN     = 16                    ; the first type of gun (units64.h)
LEFT    = $04                   ; UF_LEFT

.segment "LOWBSS"
_at_row_lo: .res 16
_at_row_hi: .res 16

.segment "BSS"
_view_dark: .res 1
_pale_y: .res 2
_trans_n: .res 1
_trans_lo: .res MAX_TRANS
_trans_hi: .res MAX_TRANS
_trans_21: .res MAX_TRANS
_trans_22: .res MAX_TRANS
_trans_23: .res MAX_TRANS
lit_21: .res MAX_TRANS          ; without a blackout
lit_22: .res MAX_TRANS
lit_23: .res MAX_TRANS
_world_w: .res 2
_band_y: .res 2
_band_rows: .res 1
_at_map: .res 2
_at_chars: .res 2
_at_flags: .res 2
_at_height_lo: .res 4
_at_height_hi: .res 4

.segment "RODATA"
; the next darker colour by luminance
darker: .byte 0, 15, 9, 14, 6, 11, 0, 10, 9, 0, 4, 0, 11, 5, 4, 12

.segment "CODE"

; void __fastcall__ view_fade(u8 level)
.proc _view_fade
        cmp #5
        bcc :+
        lda #4
:       cmp _view_dark
        beq out
        sta _view_dark
        ldx _trans_n
@next:  dex
        bmi out
        lda lit_21,x
        jsr dark
        sta _trans_21,x
        lda lit_22,x
        jsr dark
        sta _trans_22,x
        lda lit_23,x
        jsr dark
        sta _trans_23,x
        jmp @next

dark:   ldy _view_dark
        sty tmp1
@step:  dec tmp1
        bmi out
        tay
        lda darker,y
        bpl @step               ; always
out:    rts
.endproc

; s8 __fastcall__ ground_slope(s16 x): how much deeper it is 4 px to the right
; than 4 px to the left
.proc _ground_slope
        sta tmp1
        stx tmp2
        sec
        sbc #4
        bcs :+
        dex
:       jsr _ground_y
        sta tmp3
        lda tmp1
        ldx tmp2
        clc
        adc #4
        bcc :+
        inx
:       jsr _ground_y
        sec
        sbc tmp3
        rts
.endproc

.segment "START"

; void ground_start(void)
.proc _ground_start
        lda WIDTH               ; in characters
        sta _world_w
        lda WIDTH+1
        ldx #3
:       asl _world_w
        rol a
        dex
        bne :-
        sta _world_w+1
        lda BAND_TOP
        asl a
        asl a
        rol _band_y+1
        asl a
        rol _band_y+1
        sta _band_y
        lda BAND_ROWS
        sta _band_rows
        lda #>FIELD             ; the shown ones: craters change them
        sta _at_chars+1
        lda MAP
        sta _at_map
        lda MAP+1
        clc
        adc #>MISSION
        sta _at_map+1
        sta _map_hi
        lda _at_map
        sta _map_lo
:       lda _map_lo,x           ; X is 0
        clc
        adc #32
        sta _map_lo+1,x
        lda _map_hi,x
        adc #0
        sta _map_hi+1,x
        inx
        cpx #35
        bne :-
        ldx #0
        lda FLAGS
        sta _at_flags
        lda FLAGS+1
        clc
        adc #>MISSION
        sta _at_flags+1
        lda HEIGHTS             ; X is 0
        ldy HEIGHTS+1
        jsr first
:       sta _at_height_lo,x
        tya
        sta _at_height_hi,x
        jsr next
        cpx #4
        bne :-
        ldx #0
        lda COLS
        ldy COLS+1
        jsr first
:       sta _at_row_lo,x
        tya
        sta _at_row_hi,x
        jsr next
        cpx #16
        bne :-
        rts

; A, Y = the address of an array, from its place in the file
first:  sta tmp1
        tya
        clc
        adc #>MISSION
        tay
        lda tmp1
        rts
; of the next one; X counts them
next:   inx
        lda tmp1
        clc
        adc NCOLS
        sta tmp1
        bcc :+
        iny
:       rts
.endproc

y1      = ptr1                  ; of the next change
sky     = ptr2
zone    = ptr2+1                ; 1: below the clouds
left    = tmp3

; void view_start(void)
.proc _view_start
        lda #$0B
        sta $D011
        lda #0
        sta $D020
        tax
@page:  sta SCREEN_A,x
        sta SCREEN_A+$100,x
        sta SCREEN_A+$200,x
        sta SCREEN_A+$300,x
        inx
        bne @page
        lda SURFACE
        ora #8
@col:   sta COLOURS,x
        sta COLOURS+$100,x
        sta COLOURS+$200,x
        sta COLOURS+$300,x
        inx
        bne @col
        ldx #<PANEL             ; the last page: the rows of the panel. Above
        lda #0                  ; it packed files wait: fighters_load()
@end:   sta SCREEN_B+$300,x
        inx
        bne @end
        ldx #<PANEL
@panel: lda #$20
        sta SCREEN_A+$300,x
        sta SCREEN_B+$300,x
        lda #1
        sta COLOURS+$300,x
        inx
        cpx #<1000
        bne @panel

        lda CHARS
        sta ptr1
        lda CHARS+1
        clc
        adc #>MISSION
        sta ptr1+1
        lda NCHARS              ; tmp1, tmp2: where they end
        sta tmp1
        lda NCHARS+1
        ldx #3
:       asl tmp1
        rol a
        dex
        bne :-
        clc
        adc #>FIELD
        sta tmp2
        lda #<FIELD
        sta ptr2
        lda #>FIELD
        sta ptr2+1
        ldy #0
@byte:  lda ptr2
        cmp tmp1
        lda ptr2+1
        sbc tmp2
        lda #0
        bcs :+
        lda (ptr1),y
:       sta (ptr2),y
        inc ptr1
        bne :+
        inc ptr1+1
:       inc ptr2
        bne @byte
        inc ptr2+1
        lda ptr2+1
        cmp #>FIELD+8
        bne @byte

        ; the changes of colour from the top of the world down
        sty sky
        sty zone
        dey
        sty _pale_y
        lda #$7F
        sta _pale_y+1
        ldx #0                  ; of the bands, 3 bytes each
        lda NBANDS
        sta left
@band:  lda BANDS,x
        sta y1
        lda BANDS+1,x
        sta y1+1
        lda zone
        bne @in
        lda y1
        cmp ZONE_Y
        lda y1+1
        sbc ZONE_Y+1
        bcc @in
        inc zone
        lda y1
        cmp ZONE_Y
        bne @split
        lda y1+1
        cmp ZONE_Y+1
        beq @in
@split: jsr ground
        lda BANDS,x
        sta y1
        lda BANDS+1,x
        sta y1+1
@in:    ldy BANDS+2,x
        sty sky
        lda _pale_y+1
        cmp #$7F                ; not yet?
        bne @dark
        lda pale,y
        beq @dark
        lda y1
        sta _pale_y
        lda y1+1
        sta _pale_y+1
@dark:  ldy #CLOUD_COL
        lda zone
        beq :+
        ldy #GROUND_COL
:       jsr add
        inx
        inx
        inx
        dec left
        bne @band
        lda zone
        bne :+
        jsr ground
:       jmp _view_tables

ground: lda ZONE_Y              ; the clouds' colours end, the ground's begin
        sta y1
        lda ZONE_Y+1
        sta y1+1
        ldy #GROUND_COL
add:    stx tmp4
        ldx _trans_n
        lda y1
        sta _trans_lo,x
        lda y1+1
        sta _trans_hi,x
        lda sky
        sta _trans_21,x
        sta lit_21,x
        lda MISSION,y
        sta _trans_22,x
        sta lit_22,x
        lda MISSION+1,y
        sta _trans_23,x
        sta lit_23,x
        inc _trans_n
        ldx tmp4
        rts
; white, cyan, yellow, light green and light grey
pale:   .byte 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1
.endproc

; void fx_start(void)
.proc _fx_start
        ldx #0
:       lda _fx_frames,x
        sta FRAMES,x
        lda _fx_frames+$100,x
        sta FRAMES+$100,x
        inx
        bne :-
        ldx #31
:       lda _fx_smoke,x
        sta FIELD+SMOKE*8,x
        dex
        bpl :-
        ldx #127
:       lda _fx_flag,x
        sta FLAG,x
        dex
        bpl :-
        lda #7                  ; yellow, red
        sta $D025
        lda #2
        sta $D026
        ; the pole stands 9 px beyond the runway (tools/mkmission.py checks
        ; it); the flag is in the lower part of its sprites
        lda HOME_X1
        clc
        adc #11+12
        sta _flag_x
        lda HOME_X1+1
        adc #0
        sta _flag_x+1
        lda HOME_X1
        ldx HOME_X1+1
        clc
        adc #9
        bcc :+
        inx
:       jsr _ground_y
        sec
        sbc #28+7-10
        sta _flag_y
        txa
        sbc #0
        sta _flag_y+1
        jsr _dust_start
        jmp _ov_start
.endproc

kind    = tmp1
sum     = ptr1
unit    = tmp2

; void aa_start(void): finds the guns and their crews
.proc _aa_start
        lda #1
        sta _opt_aa
        ldx _ve_n
@unit:  cpx _un_n
        bcc :+
        rts
:       lda _un_type,x
        sec
        sbc #GUN
        cmp #3
        bcs @other
        sta kind
        stx unit
        ldy _gn_n
        sta _gn_kind,y
        txa
        sta _gn_unit,y
        lda #8
        sta _gn_time,y
        lda _un_flags,x
        and #LEFT
        beq :+
        lda #112-16
:       clc
        adc #16
        sta _gn_aim,y
        lda _un_yl,x            ; the foot, without the mount's height
        clc
        adc _un_h,x
        sta sum
        lda _un_yh,x
        adc #0
        sta sum+1
        tya
        asl a
        tay
        lda _un_w,x
        lsr a
        clc
        adc _un_xl,x
        sta _gn_x,y
        lda _un_xh,x
        adc #0
        sta _gn_x+1,y
        ldx kind
        lda sum
        clc                     ; - 1
        sbc _aa_mount,x
        sta _gn_y,y
        lda sum+1
        sbc #0
        sta _gn_y+1,y
        lda _aa_burst,x
        ldy _gn_n
        sta _gn_burst,y
        ldx #0
        jsr @men                ; those before his
        txa
        sta _gn_first,y
        jsr @crew
        txa
        sec
        sbc _gn_first,y
        sta _gn_crew,y
        inc _gn_n
        ldx unit
@other: inx
        jmp @unit

@men:   cpx _so_n
        bcs @out
        tya
        cmp _so_gun,x
        beq @out
        inx
        bne @men
@crew:  cpx _so_n
        bcs @out
        tya
        cmp _so_gun,x
        bne @out
        inx
        bne @crew
@out:   rts
.endproc
