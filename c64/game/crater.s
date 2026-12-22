;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; crater.s -- cuts one column of the terrain (crater.h).
; Reference: host/crater_host.c

        .setcpu "6502"
        .macpack longbranch
        .export _crater_col, _cr_col, _cr_h, _cr_first, _cr_next, _cr_end
        .export _dc_n, _dc_list
        .export _crater_start, _crater_add, _crater_tick
        .import _units_cover, _ground_type, _veh_dirty, _crater_arc
        .import _world_w, _band_y, _g_busy
        .importzp _g_x, _g_y
        .import _at_map, _at_flags, _at_height_lo, _at_height_hi
        .import _at_row_lo, _at_row_hi, _band_rows

CHR     = $C800
DYN     = 136
DYN_CHARS = 40
FREE_COL = $A000+62             ; mission64.h
NCOLS   = $A000+1
WATER   = 3                     ; ground.h
QUEUE   = 6

.segment "ZPVARS": zeropage
mp:     .res 2                  ; the column's byte in the map
p:      .res 2
g:      .res 2
cid:    .res 1
nid:    .res 1
row:    .res 1
top:    .res 1
lim:    .res 4                  ; lines to clear in each pixel column
code:   .res 1
any:    .res 1
deep:   .res 1
diff:   .res 1
buf:    .res 8

.segment "BSS"
_cr_col:   .res 2
_cr_h:     .res 4
_cr_first: .res 1
_cr_next:  .res 1
_cr_end:   .res 1
_dc_n:     .res 1
_dc_list:  .res 40
queue:                          ; places and radii, of the next one first
cq_xl:  .res QUEUE
cq_xh:  .res QUEUE
cq_yl:  .res QUEUE
cq_yh:  .res QUEUE
cq_r:   .res QUEUE
QUEUED  = * - queue
cq_n:   .res 1
cq_started: .res 1
band_lines: .res 1
cc_mid: .res 1                  ; the one that is cut: its middle,
cc_r:   .res 1
cc_top: .res 2                  ; its lines from the band's top
cc_last: .res 2                 ; and its last column
cc_d:   .res 1

.segment "CODE"

; copies element cid of the array at A (low), Y (high) to element nid
.proc dup
        sta p
        sty p+1
        ldy cid
        lda (p),y
        ldy nid
        sta (p),y
        rts
.endproc

.segment "HICODE1"

; g = the glyph of char A
.proc glyph
        ldy #0
        sty g+1
        asl a
        rol g+1
        asl a
        rol g+1
        asl a
        rol g+1
        sta g
        lda g+1
        ora #>CHR
        sta g+1
        rts
.endproc

.proc _crater_col
        clc
        lda _at_map
        adc _cr_col
        sta mp
        lda _at_map+1
        adc _cr_col+1
        sta mp+1
        ldy #0
        sty any
        lda (mp),y
        sta cid
        tay
        ldx #3
@test:  lda _at_height_lo,x
        sta p
        lda _at_height_hi,x
        sta p+1
        lda (p),y
        cmp _cr_h,x
        bcc @lower
        lda #0
        sta _cr_h,x
        beq @t2
@lower: inc any
@t2:    dex
        bpl @test
        lda any
        bne @do
@none:  rts

@do:    lda cid                 ; a column of its own
        cmp _cr_first
        bcs @own
        lda _cr_next
        cmp _cr_end
        bcs @none
        sta nid
        inc _cr_next
        ldx _band_rows
        dex
@rows:  ldy _at_row_hi,x
        lda _at_row_lo,x
        jsr dup
        dex
        bpl @rows
        ldx #3
@high:  ldy _at_height_hi,x
        lda _at_height_lo,x
        jsr dup
        dex
        bpl @high
        lda _at_flags
        ldy _at_flags+1
        jsr dup
        ldy #0
        lda nid
        sta (mp),y
        sta cid

@own:   ldx #3
        ldy cid
@set:   lda _cr_h,x
        beq @s2
        pha
        lda _at_height_lo,x
        sta p
        lda _at_height_hi,x
        sta p+1
        pla
        sta (p),y
@s2:    dex
        bpl @set

        ldx #2                  ; the lowest of the four
        lda _cr_h+3
@max:   cmp _cr_h,x
        bcs :+
        lda _cr_h,x
:       dex
        bpl @max
        sta deep
        ldx #0
        stx row
        stx top
@row:   ldx row
        lda _at_row_lo,x
        sta p
        lda _at_row_hi,x
        sta p+1
        ldy cid
        lda (p),y
        bne :+
        jmp @next
:       sta code
        lda #0                  ; lines of this cell above the new ground
        sta any
        ldx #3
@lim:   lda _cr_h,x
        sec
        sbc top
        bcs :+
        lda #0
:       cmp #8
        bcc :+
        lda #8
:       sta lim,x
        ora any
        sta any
        dex
        bpl @lim
        lda code
        jsr glyph
        ldx #0
        stx any
        stx diff
        ldy #7
@line:  lda (g),y
        cpy lim
        bcs :+
        and #$3F
:       cpy lim+1
        bcs :+
        and #$CF
:       cpy lim+2
        bcs :+
        and #$F3
:       cpy lim+3
        bcs :+
        and #$FC
:       sta buf,y
        ora any
        sta any
        lda buf,y
        eor (g),y
        ora diff
        sta diff
        dey
        bpl @line
        lda diff
        beq @next
        lda any
        bne @cut
        lda code                ; nothing left: sky
        cmp #DYN
        bcc @sky
        ldx _dc_n
        sta _dc_list,x
        inc _dc_n
@sky:   lda #0
        ldy cid
        sta (p),y
@next:  inc row
        lda top
        clc
        adc #8
        sta top
        cmp deep                ; all below is as it was
        bcs @end
        lda row
        cmp _band_rows
        bcs @end
        jmp @row
@end:   rts

@cut:   lda code
        cmp #DYN
        bcs @write              ; already its own char
        ldx _dc_n
        beq @coarse
        dex
        stx _dc_n
        lda _dc_list,x
        ldy cid
        sta (p),y
        jsr glyph
@write: ldy #7
@byte:  lda buf,y
        sta (g),y
        dey
        bpl @byte
        bmi @next
@coarse:
        lda lim                 ; no char left: all or nothing
        clc
        adc lim+1
        adc lim+2
        adc lim+3
        cmp #16
        bcs @sky
        bcc @next
.endproc

.segment "START"
; void crater_start(void)
.proc _crater_start
        lda FREE_COL
        sta _cr_first
        sta _cr_next
        lda NCOLS
        sta _cr_end
        lda _band_rows
        asl a
        asl a
        asl a
        sta band_lines
        ldx #DYN_CHARS-1
        lda #DYN
:       sta _dc_list,x
        clc
        adc #1
        dex
        bpl :-
        lda #DYN_CHARS
        sta _dc_n
        inx
        stx cq_n
        stx cq_started
        rts
.endproc

.segment "CODE"
; void __fastcall__ crater_add(u8 r), at g_x, g_y
.proc _crater_add
        ldx cq_n
        cpx #QUEUE
        bcs @out
        cmp #8                  ; the last free columns are kept for heavy
        bcs @take               ; bombs
        tay
        lda _cr_end
        sec
        sbc _cr_next
        cmp #12
        tya
        bcc @out
@take:  cmp #16
        bcc :+
        lda #15
:       sta cq_r,x
        lda _g_x
        sta cq_xl,x
        lda _g_x+1
        sta cq_xh,x
        lda _g_y
        sta cq_yl,x
        lda _g_y+1
        sta cq_yh,x
        inc cq_n
@out:   rts
.endproc

; void crater_tick(void): one column at a time
.proc _crater_tick
        lda cq_n
        bne :+
        rts
:       lda cq_started
        jne @column
        inc cq_started
        lda cq_r
        sta cc_r
        ldx #$FF                ; r / 3
        sec
:       inx
        sbc #3
        bcs :-
        stx cc_top
        lda cq_yl
        sec
        sbc cc_top
        tax
        lda cq_yh
        sbc #0
        tay
        txa
        sec
        sbc _band_y
        sta cc_top
        tya
        sbc _band_y+1
        sta cc_top+1
        lda cq_xl
        sta cc_mid
        clc
        adc cc_r
        sta cc_last
        lda cq_xh
        adc #0
        ldx #cc_last-_cr_col
        jsr @eighth
        lda cq_xl
        sec
        sbc cc_r
        sta _cr_col
        lda cq_xh
        sbc #0
        bcs :+
        lda #0
        sta _cr_col
:       ldx #0
        jsr @eighth
@column:
        lda _cr_col             ; * 8
        sta mp
        lda _cr_col+1
        asl mp
        rol a
        asl mp
        rol a
        asl mp
        rol a
        sta mp+1
        lda mp
        cmp _world_w
        lda mp+1
        sbc _world_w+1
        jcs @next
        lda _cr_col
        ldx _cr_col+1
        jsr _units_cover
        tax
        jne @next
        lda mp
        ldx mp+1
        jsr _ground_type
        cmp #WATER
        beq @next
        lda _cr_col
        asl a
        asl a
        asl a
        sec                     ; + 1
        adc #0
        sec
        sbc cc_mid
        sta cc_d
        ldx #0
@pixels: lda cc_d
        bpl :+
        eor #$FF
        clc
        adc #1
:       cmp cc_r
        lda #0
        bcs @put
        lda cc_d
        bpl :+
        eor #$FF
        clc
        adc #1
:       lsr a
        sta cid
        lda cc_r
        asl a
        asl a
        asl a
        adc cid
        tay
        lda _crater_arc,y
        clc
        adc cc_top
        tay
        lda cc_top+1
        adc #0
        bmi @none
        bne @deep
        cpy band_lines
        tya
        bcc @put
@deep:  lda band_lines
        sec
        sbc #1
        bne @put
@none:  lda #0
@put:   sta _cr_h,x
        inc cc_d
        inc cc_d
        inx
        cpx #4
        bne @pixels
        jsr _crater_col
        lda _cr_col
        jsr _veh_dirty
        lda #1
        sta _g_busy
@next:  inc _cr_col
        bne :+
        inc _cr_col+1
:       lda cc_last
        cmp _cr_col
        lda cc_last+1
        sbc _cr_col+1
        bcs @out
        lda #0
        sta cq_started
        dec cq_n
        tax
:       lda queue+1,x
        sta queue,x
        inx
        cpx #QUEUED-1
        bne :-
@out:   rts

@eighth: ldy #3                 ; A = its high byte: / 8
:       lsr a
        ror _cr_col,x
        dey
        bne :-
        sta _cr_col+1,x
        rts
.endproc
