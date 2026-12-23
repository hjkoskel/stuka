;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; ground.s -- lookups in the mission's column table (ground.h).
; Reference: host/ground_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _ground_y, _ground_type, _ground_hit_at, _map_lo, _map_hi
        .exportzp _g_x, _g_y
        .import _world_w, _band_y, _band_rows, _at_map, _at_chars, _at_flags
        .import _at_height_lo, _at_height_hi, _at_row_lo, _at_row_hi

.segment "ZPVARS": zeropage
_g_x:   .res 2
_g_y:   .res 2
ptr:    .res 2
xlow:   .res 1

.segment "BSS"
cell:   .res 1                  ; the character there
_map_lo: .res 36                ; the place in the map for each 256 px
_map_hi: .res 36

.segment "LOWCODE"              ; fills the hole before the squares

; AX = world x -> Y = column, xlow = low byte of the clamped x
.proc column
        cpx _world_w+1
        bcs @edge
@in:    sta xlow
        lsr a
        lsr a
        lsr a
        tay
        lda _map_lo,x
        sta ptr
        lda _map_hi,x
        sta ptr+1
        lda (ptr),y
        tay
        rts
@edge:  bne @out
        cmp _world_w
        bcc @in
@out:   cpx #$80
        bcc @right
        lda #0                  ; left of the world
        tax
        beq @in
@right: lda _world_w            ; right of it: the last pixel
        sec
        sbc #1
        ldx _world_w+1
        bcs @in
        dex
        bcc @in                 ; always
.endproc

.segment "CODE"

; after column: A = height below the band's top
.proc height
        lda xlow
        lsr a
        and #3
        tax
        lda _at_height_lo,x
        sta ptr
        lda _at_height_hi,x
        sta ptr+1
        lda (ptr),y
        rts
.endproc

; s16 __fastcall__ ground_y(s16 x)
.proc _ground_y
        jsr column
        jsr height
        clc
        adc _band_y
        ldx _band_y+1
        bcc :+
        inx
:       rts
.endproc

; u8 __fastcall__ ground_type(s16 x)
.proc _ground_type
        jsr column
        jsr flags
        and #7
        ldx #0
        rts
.endproc

.proc flags
        lda _at_flags
        sta ptr
        lda _at_flags+1
        sta ptr+1
        lda (ptr),y
        rts
.endproc

; u8 ground_hit_at(void): what is at (g_x, g_y)?
.proc _ground_hit_at
        lda _g_y
        sec
        sbc _band_y
        sta _g_y
        lda _g_y+1
        sbc _band_y+1
        sta _g_y+1
        bpl @band
@air:   lda #0                  ; above everything
        tax
        rts
@band:  lda _g_x
        ldx _g_x+1
        jsr column
        lda _g_y+1
        bne @ground
        lda _g_y                ; plain sky? That is the rule
        lsr a
        lsr a
        lsr a
        cmp _band_rows
        bcs @deep
        tax
        lda _at_row_lo,x
        sta ptr
        lda _at_row_hi,x
        sta ptr+1
        lda (ptr),y
        beq @air
        bne :+
@deep:  lda #0
:       sta cell
        jsr height
        cmp _g_y
        beq @ground
        bcs @above
@ground:
        jsr flags
        and #7
        cmp #3                  ; SURF_WATER
        beq @water
        lda #1
        ldx #0
        rts
@water: lda #2
        ldx #0
        rts

@above: jsr flags               ; trees and structures: the pixels shown
        bmi @air                ; SURF_SCENERY
        and #7
        cmp #3
        beq @air
        cmp #6                  ; SURF_WHEAT
        beq @air
        lda cell
        ldx #0                  ; its glyph: chars + code * 8
        stx ptr+1
        asl a
        rol ptr+1
        asl a
        rol ptr+1
        asl a
        rol ptr+1
        clc
        adc _at_chars
        sta ptr
        lda ptr+1
        adc _at_chars+1
        sta ptr+1
        lda _g_y
        and #7
        tay
        lda xlow
        and #6
        lsr a
        tax
        lda (ptr),y
        and @mask,x
        jeq @air
        lda #1
        ldx #0
        rts
@mask:  .byte $C0, $30, $0C, $03
.endproc
