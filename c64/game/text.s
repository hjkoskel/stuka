;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; text.s -- text screens (text.h). It comes with the menu.
; Reference: host/text_host.c

        .setcpu "6502"
        .export _text_c, _text_mode, _text_on, _text_at, _text_puts, _text_char, _text_from
        .export _text_num, _text_clear, _text_row, _text_tab, _menu_keys
        .importzp ptr1, ptr2, tmp1, tmp2

SCREEN  = $C000
COLOURS = $D800

.segment "MENU"
_text_c: .byte 1
at:     .word 0
row:    .word 0
tens:   .word 10000, 1000, 100, 10

; void text_mode(void)
.proc _text_mode
        lda #$0B                ; off while drawing
        sta $D011
        lda #0
        sta $D020
        sta $D021
        jsr _text_at0
        lda #25
        jsr _text_clear
        lda #$C8
        sta $D016
        lda #$0E                ; screen $C000, font $F800
        sta $D018
        rts
.endproc

; void text_on(void)
.proc _text_on
        lda #$1B
        sta $D011
        rts
.endproc

; u8 menu_keys(void): one of them at a time. If the interrupt reads its keys in
; between, it leaves no column selected: nothing is pressed for a tick.
.proc _menu_keys
        ldx #0
        lda #$BD                ; columns 1 and 6: SHIFT is row 7, row 4
        sta $DC00
        lda $DC01
        and #$90
        eor #$90
        sta tmp1
        lda #$FE                ; column 0
        sta $DC00
        ldy $DC01
        lda #$FF
        sta $DC00
        tya
        bmi :+                  ; up and down: row 7
        ldx #2
:       and #$04                ; left and right: row 2
        bne :+
        ldx #8
:       lda tmp1
        beq :+
        txa                     ; with SHIFT: up, left
        lsr a
        tax
:       tya
        and #$02                ; RETURN: row 1
        bne :+
        ldx #$10
:       txa
        ldx #0
        rts
.endproc

_text_at0:
        lda #0
        tax
; void __fastcall__ text_at(u16 at)
.proc _text_at
        sta at
        stx at+1
        rts
.endproc

; void __fastcall__ text_row(u8 row)
.proc _text_row
        ldx #0
        stx row+1
        asl a                   ; * 40
        asl a
        asl a
        sta row
        asl a
        rol row+1
        asl a
        rol row+1
        clc
        adc row
        sta row
        bcc :+
        inc row+1
:       lda #1
.endproc                        ; falls through

; void __fastcall__ text_tab(u8 col)
.proc _text_tab
        clc
        adc row
        ldx row+1
        bcc :+
        inx
:       jmp _text_at
.endproc

; void __fastcall__ text_clear(u8 rows)
.proc _text_clear
        sta tmp2
        lda at
        pha
        lda at+1
        pha
@row:   lda #40
        sta tmp1
@char:  lda #' '
        jsr _text_char
        dec tmp1
        bne @char
        dec tmp2
        bne @row
        pla
        sta at+1
        pla
        sta at
        rts
.endproc

; void __fastcall__ text_char(u8 c): X stays
.proc _text_char
        and #$3F                ; the same for ASCII and PETSCII capitals
        pha
        lda at
        sta ptr2
        lda at+1
        ora #>SCREEN
        sta ptr2+1
        ldy #0
        pla
        sta (ptr2),y
        lda ptr2+1
        eor #>(SCREEN ^ COLOURS)
        sta ptr2+1
        lda _text_c
        sta (ptr2),y
        inc at
        bne :+
        inc at+1
:       rts
.endproc

; void __fastcall__ text_puts(const char *s)
; u16 __fastcall__ text_from(u16 from)
_text_puts:
.proc _text_from
        sta ptr1
        stx ptr1+1
@char:  ldy #0
        lda (ptr1),y
        inc ptr1
        bne :+
        inc ptr1+1
:       cmp #2
        bcc @out
        jsr _text_char
        jmp @char
@out:   lda ptr1
        ldx ptr1+1
        rts
.endproc

; void __fastcall__ text_num(u16 value)
.proc _text_num
        sta ptr1
        stx ptr1+1
        ldx #0
        stx tmp2                ; no digit yet
@place: ldy #'0'
@less:  lda ptr1
        sec
        sbc tens,x
        pha
        lda ptr1+1
        sbc tens+1,x
        bcc @digit
        sta ptr1+1
        pla
        sta ptr1
        iny
        bne @less
@digit: pla
        tya
        cmp #'0'
        bne :+
        ldy tmp2
        bne :+
        lda #' '
        bne @put
:       sta tmp2
@put:   jsr _text_char
        inx
        inx
        cpx #8
        bne @place
        lda ptr1
        ora #'0'
        jmp _text_char
.endproc
