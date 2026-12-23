;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; view.s -- draws the playfield into the back buffer (view.h)
;
; The mission's column table holds one array per band row, so a cell is
; "lda array,x / sta screen,y" with x = the column's index. Rows of plain
; sky or deep soil get "lda #char / nop" patched in instead: same size.

        .setcpu "6502"
        .export _view_tables, _view_draw, _view_flip, _hud_num
        .exportzp _view_x, _view_y
        .export _hud_at, _hud_value, _hud_digits, _hud_colour, _hud_puts, back, s40lo, s40hi, rowst
        .import _map_top
        .import _view_dark
        .import _trans_n, _trans_lo, _trans_hi, _trans_21, _trans_22, _trans_23
        .import _pend, _at_map, _at_row_lo, _at_row_hi
        .importzp _flip_req
        .import last_frame, flip_due, hw_drawn

MF       = $A000
SCREEN_A = $C000
SCREEN_B = $C400
ROWS     = 21
COLS     = 39
VIEW_LINE = 55
VIEW_H   = 160
P_D011   = 0
P_D016   = 1
P_D018   = 2
P_D021   = 3
P_D022   = 4
P_D023   = 5
P_NSPLIT = 6
P_LINE   = 7
P_S21    = 13
P_S22    = 19
P_S23    = 25

.segment "ZPVARS": zeropage
_view_x:  .res 2
_view_y:  .res 2
col:      .res 2                ; camera in chars
row:      .res 1
src:      .res 2
dst:      .res 2
tmp:      .res 1
cnt:      .res 1
crow:     .res 1                ; cloud drawing
ccol:     .res 1
cwidth:   .res 1
cheight:  .res 1
cfirst:   .res 1
clast:    .res 1
skyto = cheight                 ; the first row of the world that is not empty here
prow  = crow                    ; the row being patched

.segment "BSS"
back:     .res 1                ; 0: draw into A, 1: into B
lead:     .res 72               ; the empty rows at the top of the band, for 16 columns
cl_x:     .res 2                ; cloud arrays
cl_xh:    .res 2
cl_y:     .res 2
cl_s:     .res 2
_hud_at:    .res 2
_hud_value: .res 2
_hud_digits: .res 1
_hud_colour: .res 1

.segment "PAGE2"
rowst:  .res 64                 ; buffer A, buffer B from 32 on
        .assert <rowst < 192, lderror, "rowst crosses a page"

.segment "RODATA"
s40lo:  .repeat ROWS, I
        .byte <(I * 40)
        .endrepeat
s40hi:  .repeat ROWS, I
        .byte >(I * 40)
        .endrepeat
p10lo:  .byte <10000, <1000, <100, <10
p10hi:  .byte >10000, >1000, >100, >10

.segment "CODE"

.segment "START"
; void view_tables(void): addresses that do not change during a mission
.proc _view_tables
        lda #0
        sta back
        lda #$FF                ; nothing is known about the rows
        sta blit_a_key
        sta blit_b_key
        ldx #63
:       sta rowst,x
        dex
        bpl :-
        lda MF+32               ; clouds: four arrays of nclouds
        sta cl_x
        lda MF+33
        clc
        adc #>MF
        sta cl_x+1
        ldx #0
@cl:    lda cl_x,x
        clc
        adc MF+7
        sta cl_x+2,x
        lda cl_x+1,x
        adc #0
        sta cl_x+3,x
        inx
        inx
        cpx #6
        bne @cl
        ; patch the cloud loop
        lda cl_x
        sta cld_x+1
        lda cl_x+1
        sta cld_x+2
        lda cl_xh
        sta cld_xh+1
        lda cl_xh+1
        sta cld_xh+2
        lda cl_y
        sta cld_y+1
        lda cl_y+1
        sta cld_y+2
        lda cl_s
        sta cld_s+1
        lda cl_s+1
        sta cld_s+2

        ; the empty rows at the top of the band. In flight they only become
        ; more: craters empty cells, no rubble is higher than its building
        lda _at_map
        sta src
        lda _at_map+1
        sta src+1
        lda #0
        sta crow
@block: lda #16
        sta cnt
        lda MF+3
        sta cfirst
@column:
        ldy #0
        lda (src),y
        tay
        ldx #0
@down:  cpx cfirst
        bcs @right
        lda _at_row_lo,x
        sta dst
        lda _at_row_hi,x
        sta dst+1
        inx
        lda (dst),y
        beq @down
        dex
        stx cfirst
@right: inc src
        bne :+
        inc src+1
:       dec cnt
        bne @column
        ldx crow
        lda cfirst
        sta lead,x
        inx
        stx crow
        cpx #72                 ; what is right of the world does not matter
        bne @block
        ldx #71                 ; two blocks are 256 px: for ground.s
        ldy #35
@two:   lda lead,x
        dex
        cmp lead,x
        bcc :+
        lda lead,x
:       sta _map_top,y
        dex
        dey
        bpl @two
        rts
.endproc

.segment "CODE"

; What each row of a buffer holds: 0 nothing but sky, 2 nothing but deep
; soil, anything else: other things, overlays too (they mark their rows).
.macro BLIT name, screen, st, name_key, name_deep, name_top
.segment "BSS"
name_key: .res 1                ; the row the code below is patched for
name_deep: .res 1               ; the screen row where it stops, if not ROWS
name_top: .res 1                ; the screen row where it began last time
.segment "CODE"
.proc name
        lda skyto               ; rows of plain sky at the top of the view
        sec
        sbc row
        bcs :+
        lda #0
:       cmp #ROWS
        bcc :+
        lda #ROWS
:       sta tmp
        tax
        bne :+
        jmp band
:       ldy #0                  ; how many must be cleared?
@count: lda st-1,x
        beq :+
        iny
:       dex
        bne @count
        tya
        bne :+
        jmp clean
:       cpy #6
        bcs full
        ldx tmp                 ; a few: one by one
@one:   lda st-1,x
        beq @next
        lda s40lo-1,x
        sta @row+1
        lda s40hi-1,x
        ora #>screen
        sta @row+2
        lda #0
        sta st-1,x
        ldy #COLS-1
@row:   sta $FFFF,y
        dey
        bpl @row
@next:  dex
        bne @one
        jmp clean

full:   lda tmp
        asl a                   ; enter the stores where tmp rows are left
        adc tmp
        eor #$FF
        sec
        adc #<(stores + ROWS*3)
        sta enter+1
        lda #>(stores + ROWS*3)
        sbc #0
        sta enter+2
        ldy #COLS-1
        lda #0
enter:  jmp $FFFF
stores: .repeat ::ROWS, I
        sta screen+(::ROWS-1-I)*40,y
        .endrepeat
        dey
        bpl enter
        ldx tmp
:       sta st-1,x
        dex
        bne :-
clean:  lda tmp
        cmp #ROWS
        bcc band
        lda #$FF                ; the terrain's rows are unmarked now: patch
        sta name_key            ; and mark them when they come back
        rts

band:   clc                     ; map + col -> the ldx below
        lda _at_map
        adc col
        sta mapsrc+1
        lda _at_map+1
        adc col+1
        sta mapsrc+2

        lda MF+2                ; the first row of deep soil
        clc
        adc MF+3
        sec
        sbc row
        cmp #ROWS
        bcc :+
        lda #ROWS
:       tax
        tay
@deep:  cpx #ROWS               ; is it all there?
        bcs @there
        lda st,x
        inx
        cmp #2
        beq @deep
        ldy #ROWS               ; no: draw it
@there: lda row
        cmp name_key
        bne patch
        cpy name_deep
        bne patch
        jmp draw

; one source per screen row, from row tmp on
patch:  sta name_key
        sty name_deep
        lda MF+2                ; from the band's first row on, empty or not
        sec
        sbc row
        bcs :+
        lda #0
:       sta prow
        asl a
        adc prow
        asl a
        tax                     ; offset into the unrolled code
        lda row
        clc
        adc prow
        sec
        sbc MF+2                ; band row of the first of them
        sta cnt
        lda tmp
        sta name_top
@patch: ldy prow
        cpy name_deep
        beq @stop
        ldy cnt
        cpy MF+3
        bcs @deep
        lda #$BD                ; lda abs,x
        sta cells,x
        lda _at_row_lo,y
        sta cells+1,x
        lda _at_row_hi,y
        sta cells+2,x
        ldy prow
        lda #1
        bne @mark               ; always
@deep:  lda #$A9                ; lda #char / nop
        sta cells,x
        lda MF+6
        sta cells+1,x
        lda #$EA
        sta cells+2,x
        ldy prow
        lda #2
@mark:  cpy tmp                 ; the empty ones have been cleared
        bcc :+
        sta st,y
:       inc cnt
        inc prow
        txa
        clc
        adc #6
        tax
        cpx #ROWS*6
        bne @patch
        beq draw                ; always
@stop:  lda #$4C                ; jmp colend
        sta cells,x
        lda #<colend
        sta cells+1,x
        lda #>colend
        sta cells+2,x

draw:   ldx tmp
@seen:  cpx name_top            ; rows that were empty last time
        bcs :+
        lda #1
        sta st,x
        inx
        bne @seen
:       lda tmp
        sta name_top
        asl a
        adc tmp
        asl a
        adc #<cells
        sta start+1
        lda #>cells
        adc #0
        sta start+2
        ldy #COLS-1
mapsrc: ldx $FFFF,y
start:  jmp $FFFF
cells:  .repeat ::ROWS, I
        lda $FFFF,x
        sta screen+I*40,y
        .endrepeat
colend: dey
        bmi @done
        jmp mapsrc
@done:  rts
.endproc
.endmacro

        BLIT blit_a, SCREEN_A, rowst, blit_a_key, blit_a_deep, blit_a_top
        BLIT blit_b, SCREEN_B, rowst+32, blit_b_key, blit_b_deep, blit_b_top

; void view_draw(void)
.proc _view_draw
        lda _view_x             ; camera in chars; fine scroll = 7 - (cam & 7)
        and #7
        eor #7
        ora #$10                ; multicolour, 38 columns
        sta _pend+P_D016
        lda _view_y
        and #7
        eor #7
        ora #$10                ; display on, 24 rows
        ldx _view_dark
        cpx #4
        bcc :+
        ora #$60                ; blacked out: invalid mode, all black
:       sta _pend+P_D011
        lda _view_x+1
        sta col+1
        lda _view_x
        lsr col+1
        ror a
        lsr col+1
        ror a
        lsr col+1
        ror a
        sta col
        lda _view_y+1
        sta tmp
        lda _view_y
        lsr tmp
        ror a
        lsr tmp
        ror a
        lsr tmp
        ror a
        sta row

        lda MF+2                ; how many of the band's rows are empty here?
        sta skyto
        sec
        sbc row
        bcc :+
        cmp #ROWS
        bcs @far
:       lda col+1               ; the view covers three blocks of 16 columns
        asl a
        asl a
        asl a
        asl a
        sta tmp
        lda col
        lsr a
        lsr a
        lsr a
        lsr a
        ora tmp
        tax
        lda lead,x
        cmp lead+1,x
        bcc :+
        lda lead+1,x
:       cmp lead+2,x
        bcc :+
        lda lead+2,x
:       sta tmp
        lda col
        and #15
        cmp #10                 ; or four
        lda tmp
        bcc :+
        cmp lead+3,x
        bcc :+
        lda lead+3,x
:       clc
        adc skyto
        sta skyto
@far:
        lda back
        bne @b
        lda #$02                ; screen $C000, charset $C800
        sta _pend+P_D018
        jsr blit_a
        jmp @drawn
@b:     lda #$12
        sta _pend+P_D018
        jsr blit_b
@drawn: jsr clouds
        jmp splits
.endproc

; The clouds in view, over the sky
clouds:
        lda back                ; which half of rowst
        beq :+
        lda #32
:       clc
        adc #<rowst
        sta cl_mark+1
        lda row                 ; quick exit near the ground
        cmp MF+2
        bcs cl_done
        ldx MF+7
cl_next: dex
        bpl cl_one
cl_done: rts
cl_one: stx cnt
cld_y:  lda $FFFF,x             ; first row on the screen
        sec
        sbc row
        sta crow
        bcs @below
        cmp #<-8                ; clouds are at most 7 rows high
        bcc cl_next
        bcs @xpos
@below: cmp #ROWS
        bcs cl_next
@xpos:
cld_x:  lda $FFFF,x
        sec
        sbc col
        sta ccol
cld_xh: lda $FFFF,x
        sbc col+1
        beq @right
        cmp #$FF
        bne cl_next
        lda ccol                ; starts left of the view: -1 to -31
        cmp #<-31
        bcc cl_next
        bcs @shape
@right: lda ccol
        cmp #COLS
        bcs cl_next
@shape:
cld_s:  lda $FFFF,x
        asl a
        clc
        adc MF+34               ; shape table
        sta src
        lda MF+35
        adc #>MF
        sta src+1
        ldy #0
        lda (src),y
        tax
        iny
        lda (src),y
        clc
        adc #>MF
        sta src+1
        stx src
        dey
        lda (src),y
        sta cwidth
        iny
        lda (src),y
        sta cheight

        ; visible columns of the shape: cfirst .. clast-1
        lda #0
        ldx ccol
        bpl @cf
        sec
        sbc ccol
        cmp cwidth
        bcs cl_out
@cf:    sta cfirst
        lda #COLS
        sec
        sbc ccol                ; also right for a negative ccol
        cmp cwidth
        bcc @cl
        lda cwidth
@cl:    sta clast
        clc                     ; skip width and height
        lda src
        adc #2
        sta src
        bcc cl_rows
        inc src+1

cl_rows:  ldx crow
        cpx #ROWS
        bcs cl_skip               ; above (negative) or below the view
        lda s40lo,x             ; dst + y = screen cell of shape column y
        clc
        adc ccol
        sta dst
        lda s40hi,x
        adc #>SCREEN_A
cl_mark: sta rowst,x
        ldx ccol
        bpl :+
        sec
        sbc #1
:       ldx back
        beq :+
        clc
        adc #4
:       sta dst+1
        ldy cfirst
@cell:  lda (src),y
        beq @hole
        sta (dst),y
@hole:  iny
        cpy clast
        bcc @cell
cl_skip:  lda src
        clc
        adc cwidth
        sta src
        bcc :+
        inc src+1
:       inc crow
        dec cheight
        bne cl_rows
cl_out:   ldx cnt
        jmp cl_next

; The colour changes that fall into the view -> pend
.proc splits
        lda #0
        sta _pend+P_NSPLIT
        tax
@next:  cpx _trans_n
        bcs @done
        lda _trans_lo,x
        sec
        sbc _view_y
        sta tmp
        lda _trans_hi,x
        sbc _view_y+1
        bcc @top                ; above the view: its colours at the top
        bne @done               ; far below
        lda tmp
        beq @top
        cmp #VIEW_H
        bcs @done
        ldy _pend+P_NSPLIT
        clc
        adc #VIEW_LINE
        sta _pend+P_LINE,y
        lda _trans_21,x
        sta _pend+P_S21,y
        lda _trans_22,x
        sta _pend+P_S22,y
        lda _trans_23,x
        sta _pend+P_S23,y
        inc _pend+P_NSPLIT
        inx
        bne @next
@top:   lda _trans_21,x
        sta _pend+P_D021
        lda _trans_22,x
        sta _pend+P_D022
        lda _trans_23,x
        sta _pend+P_D023
        inx
        bne @next
@done:  rts
.endproc

; void view_flip(void)
.proc _view_flip
        lda back
        eor #1
        sta back
        lda last_frame
        clc
        adc #2
        sta flip_due
        lda #1
        sta _flip_req
        jmp hw_drawn
.endproc

; void hud_num(void): hud_value at offset hud_at, blanks before it
.proc _hud_num
        lda _hud_at
        sta dst
        sta src
        lda _hud_at+1
        clc
        adc #>SCREEN_A
        sta dst+1
        adc #4
        sta src+1
        lda #5
        sec
        sbc _hud_digits
        tax
        ldy #0
        sty cwidth              ; 0 until the first digit that is not 0
        cpx #4
        beq @last
@digit: lda #'0'-1
        sta tmp
@sub:   inc tmp
        lda _hud_value
        sec
        sbc p10lo,x
        sta cnt
        lda _hud_value+1
        sbc p10hi,x
        bcc @store
        sta _hud_value+1
        lda cnt
        sta _hud_value
        jmp @sub
@store: lda tmp
        cmp #'0'
        bne @show
        bit cwidth
        bmi @put
        lda #' '
        bne @put
@show:  lda #$80
        sta cwidth
        lda tmp
@put:   sta (dst),y
        sta (src),y
        iny
        inx
        cpx #4
        bne @digit
@last:  lda _hud_value
        ora #'0'
        sta (dst),y
        sta (src),y
        rts
.endproc

; void __fastcall__ hud_puts(const char *s)
.proc _hud_puts
        sta @load+1
        stx @load+2
        lda _hud_at
        sta @a+1
        sta @b+1
        sta @c+1
        lda _hud_at+1
        clc
        adc #>SCREEN_A
        sta @a+2
        adc #>(SCREEN_B - SCREEN_A)
        sta @b+2
        adc #>($D800 - SCREEN_B)
        sta @c+2
        ldx #0
@load:  lda $FFFF,x
        cmp #2                  ; 0, or 1: another page follows
        bcc @end
        and #$3F
        jsr @put
        bne @load               ; always: x is not 0
@pad:   lda #$20
        jsr @put
@end:   cpx _hud_digits
        bcc @pad
        rts
@put:
@a:     sta $FFFF,x
@b:     sta $FFFF,x
        lda _hud_colour
@c:     sta $FFFF,x
        inx
        rts
.endproc
