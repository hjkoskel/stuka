;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; overlay.s -- see overlay.h. Reference: host/overlay_host.c

        .setcpu "6502"
        .export _ov_start, _ov_begin, _ov_dot, _ov_dot2, _ov_smoke, _ov_phase
        .export _ov_col, ov_puff
        .export ov_alloc, ov_stamp, ov_own
        .exportzp _ov_role, ov_now, ov_before, ox, oy, backhi, mark
        .import so_c0, so_c1, so_c2
        .import pi_at, pi_new
        .importzp NPICS
        .import back, s40lo, s40hi, rowst
        .importzp _view_x, _view_y, _g_x, _g_y

CHR     = $C800
SMOKE   = 116
OV      = 176                   ; characters 176-255
OVN     = 80
LEVELS  = 6

.segment "ZPVARS": zeropage
_ov_role: .res 1
ox:     .res 2                  ; world px of the matrix's top left cell
oy:     .res 2
scr:    .res 2
gl:     .res 2
gsrc:   .res 2
px:     .res 1
py:     .res 1
backhi: .res 1
mark:   .res 2                  ; this buffer's half of rowst (view.s)
ov_now: .res 1                  ; the number of this tick's picture
ov_before: .res 1                  ; and of the one on the screen
last:   .res 1                  ; the last char given out
full:   .res 1
left:   .res 1

.segment "BSS"
_ov_phase: .res 1
ov_stamp: .res OVN              ; the last picture that uses it
ov_own: .res OVN                ; the vehicle picture it belongs to, + 1

.segment "RODATA"
fill:   .byte $00, $55, $AA, $FF
bits:   .byte $C0, $C0, $30, $30, $0C, $0C, $03, $03    ; by px
clear:  .byte $3F, $3F, $CF, $CF, $F3, $F3, $FC, $FC
gllo:   .repeat OVN, I
        .byte <(CHR + (OV + I) * 8)
        .endrepeat
glhi:   .repeat OVN, I
        .byte >(CHR + (OV + I) * 8)
        .endrepeat
drift:  .byte 0, 0, 1, 1, 2, 3  ; the wind, by height
wobble: .byte 0, 0, 1, 1, 0, 1, 0, 0
level:  .byte SMOKE, SMOKE, SMOKE+1, SMOKE+1, SMOKE+2, SMOKE+3

.segment "CODE"

; void ov_start(void): all are free
.segment "START"
.proc _ov_start
        ldx #OVN-1
        lda #0
        sta last
:       sta ov_stamp,x
        sta ov_own,x
        dex
        bpl :-
        lda #2
        sta ov_now
        rts
.endproc

.segment "CODE"

.proc _ov_begin
        lda _view_x
        and #$F8
        sta ox
        lda _view_x+1
        sta ox+1
        lda _view_y
        and #$F8
        sta oy
        lda _view_y+1
        sta oy+1
        lda ov_now
        cmp #250                ; start again at low numbers
        bcc @count
        ldx #OVN-1
:       lda ov_stamp,x
        jsr lower
        sta ov_stamp,x
        dex
        bpl :-
        ldx #NPICS-1
:       lda pi_new,x
        jsr lower
        sta pi_new,x
        dex
        bpl :-
        lda #250-240
@count: sta ov_before
        clc
        adc #1
        sta ov_now
        lda #0
        sta full
        ldx #$C0
        lda back
        beq :+
        ldx #$C4
        lda #32
:       stx backhi
        clc                     ; this buffer's rows: marked when drawn on
        adc #<rowst
        sta mark
        sta ov_dot_mark+1
        lda #>rowst
        sta mark+1
        rts
.endproc

.proc lower
        sec
        sbc #240
        bcs :+
        lda #0
:       rts
.endproc

; X = a char that neither this picture nor the one on the screen uses, or
; carry set: none left. Keeps Y.
.proc ov_alloc
        lda full
        bne @none
        ldx last
@up:    inx
        cpx #OVN
        beq @wrap
        lda ov_stamp,x
        cmp ov_before
        bcs @up
        bcc @take
@wrap:  ldx #$FF
@low:   inx
        lda ov_stamp,x
        cmp ov_before
        bcc @take
        cpx last
        bne @low
        inc full
@none:  sec
        rts
@take:  lda ov_now
        sta ov_stamp,x
        stx last
        lda ov_own,x
        bne @owned
        rts                     ; the carry is clear
@owned: sty @y+1
        tay                     ; a picture that nobody showed breaks up
        bmi @man
        lda #$FF
        sta pi_at-1,y
@gone:  lda #0
        sta ov_own,x
@y:     ldy #0
        clc
        rts
@man:   txa                     ; a soldier's, if he still uses it
        clc
        adc #OV
        cmp so_c0-128,y
        beq :+
        cmp so_c1-128,y
        beq :+
        cmp so_c2-128,y
        bne @gone
:       lda #0
        sta so_c0-128,y
        beq @gone
.endproc

_ov_dot:
        lda _g_x                ; the cell: column 0-38
        sec
        sbc ox
        tax
        lda _g_x+1
        sbc ox+1
        beq @near
        cmp #1
        bne dout
        cpx #<312
        bcs dout
        txa
        lsr a
        lsr a
        lsr a
        ora #32
        bne @col
@near:  txa
        lsr a
        lsr a
        lsr a
@col:   tay
        stx px
        lda _g_y
        sec
        sbc oy
        sta py
        lda _g_y+1
        sbc oy+1
        bne dout
        lda py
        cmp #168
        bcs dout
        lsr a
        lsr a
        lsr a
        tax
        lda s40lo,x
        sta scr
        lda s40hi,x
        ora backhi
        sta scr+1
ov_dot_mark:
        sta rowst,x
        lda (scr),y
        cmp #OV
        bcc dnew
        tax
        lda ov_own-OV,x
        bne dcopy               ; a vehicle's stays as it is
        lda gllo-OV,x
        sta gl
        lda glhi-OV,x
        sta gl+1
dhave:  lda px
        and #7
        tax
        lda bits,x
        ldy _ov_role
        and fill,y
        sta gsrc
        lda py
        and #7
        tay
        lda (gl),y
        and clear,x
        ora gsrc
        sta (gl),y
        clc
        rts
dcopy:  txa
dnew:   jsr newchar
        bcc dhave
dout:   sec                     ; nothing drawn
        rts

; void ov_dot2(void): 2 px tall, but only as far as its cell goes
.proc _ov_dot2
        jsr _ov_dot
        bcs @rts
        iny
        cpy #8
        bcs @rts
        lda (gl),y
        and clear,x
        ora gsrc
        sta (gl),y
@rts:   rts
.endproc

; A = the char under the cell (scr),y -> A = a copy of its own in the
; cell. Carry set: none left.
.proc newchar
        sta gsrc
        jsr ov_alloc
        bcs @full
        lda gllo,x
        sta gl
        lda glhi,x
        sta gl+1
        txa
        adc #OV
        sta (scr),y
        sty @y+1
        lda gsrc
        bne @copy
        .repeat 8, I            ; sky
        ldy #I
        sta (gl),y
        .endrepeat
        beq @done
@copy:  tay                     ; its address: CHR + 8 * A
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a
        ora #>CHR
        sta gsrc+1
        tya
        asl a
        asl a
        asl a
        sta gsrc
        ldy #7
        .repeat 7
        lda (gsrc),y
        sta (gl),y
        dey
        .endrepeat
        lda (gsrc),y
        sta (gl),y
@done:
@y:     ldy #0
        clc
@full:  rts
.endproc

; void ov_smoke(void): LEVELS cells upward, over plain sky only
.proc _ov_smoke
        lda _g_x                ; column + 8, 0-63
        sec
        sbc ox
        tax
        lda _g_x+1
        sbc ox+1
        tay
        txa
        clc
        adc #64
        tax
        tya
        adc #0
        cmp #2
        bcs @out
        lsr a
        txa
        ror a
        lsr a
        lsr a
        sta px
        lda _g_y
        sec
        sbc oy
        tax
        lda _g_y+1
        sbc oy+1
        bne @out
        txa
        lsr a
        lsr a
        lsr a
        sta py
        ldx #0
@cell:  ldy py
        cpy #21
        bcs @up
        lda s40lo,y
        sta scr
        lda s40hi,y
        ora backhi
        sta scr+1
        sta (mark),y
        txa                     ; the bends move upward
        sec
        sbc _ov_phase
        and #7
        tay
        lda px
        clc
        adc drift,x
        adc wobble,y
        sbc #7                  ; carry is clear: - 8
        tay
        cpy #39                 ; also when left of the view
        bcs @up
        lda (scr),y
        bne @up
        lda level,x
        sta (scr),y
@up:    dec py
        bmi @out
        inx
        cpx #LEVELS
        bne @cell
@out:   rts
.endproc

; void __fastcall__ ov_col(u8 n): n + 1 px upward from g_x, g_y; changes
; g_y. Reference: ov_dot() for each
.proc _ov_col
        sta left
@cell:  jsr _ov_dot
        bcs @up
@in:    dec left
        bmi @out
        lda _g_y
        bne :+
        dec _g_y+1
:       dec _g_y
        dey
        bmi @cell
        lda (gl),y
        and clear,x
        ora gsrc
        sta (gl),y
        jmp @in
@up:    dec left
        bmi @out
        lda _g_y
        bne :+
        dec _g_y+1
:       dec _g_y
        jmp @cell
@out:   rts
.endproc

; A = ticks left: a cell of smoke at g_x, g_y, where only sky is
.proc ov_puff
        lsr a
        lsr a
        lsr a
        eor #3
        ora #SMOKE
        tax
        lda _g_x
        sec
        sbc ox
        sta px
        lda _g_x+1
        sbc ox+1
        beq :+
        cmp #1
        bne @out
        lda px
        cmp #<312
        bcs @out
        lda #1
:       lsr a
        lda px
        ror a
        lsr a
        lsr a
        sta px
        lda _g_y
        sec
        sbc oy
        tay
        lda _g_y+1
        sbc oy+1
        bne @out
        tya
        lsr a
        lsr a
        lsr a
        tay
        cpy #21
        bcs @out
        lda s40lo,y
        sta scr
        lda s40hi,y
        ora backhi
        sta scr+1
        sta (mark),y
        ldy px
        lda (scr),y
        bne @out
        txa
        sta (scr),y
@out:   rts
.endproc
