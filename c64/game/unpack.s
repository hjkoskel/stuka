;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; unpack.s -- unpacks what tools/pack.py packed (described there), from
; melee64's unpack.inc. The caller sets src (packed data) and dst (output).
; Y is 0 outside the copy loops (the bit reads use (src),y). No part of the
; output may end at $FFFF.

        .setcpu "6502"
        .export unpack
        .exportzp unp_src = src, unp_dst = dst

; the KERNAL has finished with these, and the game gets them cleared
src     = $F0
dst     = $F2
cp      = $F4
lenlo   = $F6
lenhi   = $F7
bitbuf  = $F8

.segment "CODE"
.macro GETBIT                       ; the next bit to C
        asl bitbuf
        bne :+
        jsr reload
:
.endmacro

; copy lenhi * 256 + lenlo bytes from (cp) to (dst), upward one by one
; (a match may overlap what it writes), advancing both
copy:   ldx lenhi
        beq @rest
@page:  lda (cp),y
        sta (dst),y
        iny
        bne @page
        inc cp+1
        inc dst+1
        dex
        bne @page
@rest:  lda lenlo
        beq @out
@byte:  lda (cp),y
        sta (dst),y
        iny
        cpy lenlo
        bne @byte
        tya
        clc
        adc cp
        sta cp
        bcc :+
        inc cp+1
:       tya
        clc
        adc dst
        sta dst
        bcc @out
        inc dst+1
@out:   rts

; a gamma code to lenlo / lenhi
gamma:  ldx #0
        stx lenhi
        inx
        stx lenlo
        dex
@zero:  GETBIT                      ; the zeros before the leading 1
        bcs @ones
        inx
        bne @zero
@ones:  cpx #0
        beq @out
@bit:   GETBIT
        rol lenlo
        rol lenhi
        dex
        bne @bit
@out:   rts

; the next bit byte (GETBIT's), its top bit to C
reload:
        lda (src),y
        inc src
        bne :+
        inc src+1
:       sec
        rol a
        sta bitbuf
        rts

unpack: lda #$80                    ; no bits yet
        sta bitbuf
next:   ldy #0
        GETBIT
        bcs match
        jsr gamma                   ; literal run: its length, 1..256
        lda src                     ; copied from the stream itself
        sta cp
        lda src+1
        sta cp+1
        jsr copy
        lda cp
        sta src
        lda cp+1
        sta src+1                   ; (never 0)
        bne next

match:  jsr gamma                   ; offset high byte + 1 (256: the end)
        lda lenhi
        bne unp_done
        ldx lenlo
        dex
        stx cp+1                    ; (the high byte, for now)
        lda (src),y                 ; offset low byte
        inc src
        bne :+
        inc src+1
:       eor #$FF                    ; cp = dst - (hi * 256 + lo) - 1:
        clc                         ; dst + (255 - lo), its carry the
        adc dst                     ; borrow of dst - lo - 1
        sta cp
        lda dst+1
        sbc cp+1
        sta cp+1
        jsr gamma                   ; length - 1
        inc lenlo
        bne :+
        inc lenhi
:       jsr copy
        lda dst+1                   ; (never 0)
        bne next
unp_done:                           ; the end
        rts
