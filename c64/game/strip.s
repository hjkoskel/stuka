;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; strip.s -- the panel's third row: news, or a map (strip.h).
; Reference: host/strip_host.c

        .setcpu "6502"
        .export _strip_start, _strip_draw, _news
        .import _ms_result, _un_n, _un_flags, _un_type, _un_xl, _un_xh, _fl_x
        .import _fi_st, _fi_xl, _fi_xh, _fi_flags
        .import _hud_at, _hud_colour, _hud_digits, _hud_puts, umul8
        .importzp ptr1, tmp1

MISSION = $A000                 ; mission64.h
HOME_X0 = MISSION+18
HOME_X1 = MISSION+20
SCALE   = MISSION+72
WIDTH   = 38
AT      = 23*40+1               ; row 23, column 1
PAGE_TIME = 38
GUN     = 1                     ; what a character shows
TARGET  = 2
HOME    = 3
ENEMY   = 4                     ; fighters
PLANE   = 6
GUN_FIRST = 16                  ; unit types: 3 guns

.segment "BSS"
nw_at:  .res 2
nw_first: .res 2
state:
nw_new: .res 1
nw_time: .res 1
st_i:   .res 1
cell:   .res WIDTH
STATE   = * - state
turns:  .res 1

.segment "RODATA"
glyph:  .byte $2D, $1F, $1D, $00, $1E, $1E, $1E
colour: .byte 11, 7, 10, 13, 10, 14, 1
news_colour: .byte 3, 13, 13, 10        ; by ms_result

.segment "CODE"

; void strip_start(void)
.proc _strip_start
        ldx #STATE-1
        lda #0
@clear: sta state,x
        dex
        bpl @clear
        rts
.endproc

; void __fastcall__ news(u16 at)
.proc _news
        sta nw_at
        sta nw_first
        txa
        clc
        adc #>MISSION
        sta nw_at+1
        sta nw_first+1
        lda #1
        sta nw_new
        rts
.endproc

.proc page
        lda #<(23*40+1)
        sta _hud_at
        lda #>(23*40+1)
        sta _hud_at+1
        ldx _ms_result
        lda news_colour,x
        sta _hud_colour
        lda #WIDTH
        sta _hud_digits
        lda #PAGE_TIME
        sta nw_time
        lda nw_at
        ldx nw_at+1
        jmp _hud_puts
.endproc

; X = the character of world x = A:X (high byte in X)
.proc col_of
        sta tmp1
        txa                     ; / 64
        asl tmp1
        rol a
        asl tmp1
        rol a
        ldy SCALE
        jsr umul8               ; the high byte in A
        cmp #WIDTH
        bcc :+
        lda #WIDTH-1
:       tax
        rts
.endproc

; void strip_draw(void)
.proc _strip_draw
        lda nw_new
        beq @old
        dec nw_new
        beq page
@old:   lda nw_time
        beq @map
        dec nw_time
        bne @done
        lda nw_at               ; the next page
        sta ptr1
        lda nw_at+1
        sta ptr1+1
        ldy #$FF
@end:   iny
        lda (ptr1),y
        cmp #2
        bcs @end
        lsr a                   ; carry set: there is one
        bcc @last
        tya
        adc nw_at
        sta nw_at
        bcc page
        inc nw_at+1
        bne page
@last:  lda _ms_result          ; the end of the mission: again and again
        beq @map
        lda nw_first
        sta nw_at
        lda nw_first+1
        sta nw_at+1
        jmp page
@done:  rts

@map:   lda #4
        sta turns
@unit:  ldy st_i
        cpy _un_n
        bcs show
        lda _un_flags,y
        bpl @next
        ldx #TARGET
        lsr a
        bcs @mark
        dex
        lda _un_type,y
        sbc #GUN_FIRST-1        ; carry is clear
        cmp #3
        bcs @next
@mark:  stx kind
        lda _un_xh,y
        tax
        lda _un_xl,y
        jsr col_of
        lda kind
        cmp cell,x
        bcc @next
        sta cell,x
@next:  inc st_i
        dec turns
        bne @unit
        rts
.endproc

.proc show
        lda HOME_X1
        ldx HOME_X1+1
        jsr col_of
        stx turns
        lda HOME_X0
        ldx HOME_X0+1
        jsr col_of
        lda #HOME
@home:  sta cell,x
        cpx turns
        inx
        bcc @home
        ldy #5
@air:   lda _fi_st,y
        beq @no
        sty turns
        lda _fi_xh,y
        tax
        lda _fi_xl,y
        jsr col_of
        ldy turns
        lda _fi_flags,y         ; bit 7: German
        asl a
        lda #ENEMY
        adc #0
        sta cell,x
@no:    dey
        bpl @air
        lda _fl_x
        ldx _fl_x+1
        bpl :+
        lda #0
        tax
:       jsr col_of
        lda #PLANE
        sta cell,x
        ldx #WIDTH-1
@put:   ldy cell,x
        lda glyph,y
        sta $C000+AT,x
        sta $C400+AT,x
        lda colour,y
        sta $D800+AT,x
        dex
        bpl @put
        jmp _strip_start
.endproc

.segment "BSS"
kind:   .res 1
