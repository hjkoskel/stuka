;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; himem.s -- fills the RAM under the KERNAL at the start: the panel's font
; ($F800) and the code of HICODE1 and HICODE2. Their load images lie where the
; BSS is later, so start.s calls this before it clears the BSS. Writes go to
; RAM also while the ROM is banked in. HICODE only runs after hw_init().

        .setcpu "6502"
        .export himem_copy
        .import __HICODE1_LOAD__, __HICODE1_RUN__, __HICODE1_SIZE__
        .import __FONT_LOAD__, __FONT_RUN__, __FONT_SIZE__
        .import __HICODE2_LOAD__, __HICODE2_RUN__, __HICODE2_SIZE__
        .import __FLIGHT_START__, __FLIGHT_SIZE__
        .importzp ptr1, ptr2

.segment "ONCE"

.macro PIECE from, to, size
        .word from, to, size
.endmacro
pieces: PIECE __HICODE1_LOAD__, __HICODE1_RUN__, __HICODE1_SIZE__
        PIECE __FONT_LOAD__, __FONT_RUN__, __FONT_SIZE__
        PIECE __HICODE2_LOAD__, __HICODE2_RUN__, __HICODE2_SIZE__
        PIECE $0400, __FLIGHT_START__, __FLIGHT_SIZE__  ; the menu's third part, from boot.s
END     = * - pieces

.proc himem_copy
        ldx #0
@piece: lda pieces,x
        sta ptr1
        lda pieces+1,x
        sta ptr1+1
        lda pieces+2,x
        sta ptr2
        lda pieces+3,x
        sta ptr2+1
        ldy #0
@byte:  lda pieces+4,x          ; the bytes left
        ora pieces+5,x
        beq @next
        lda (ptr1),y
        sta (ptr2),y
        inc ptr1
        bne :+
        inc ptr1+1
:       inc ptr2
        bne :+
        inc ptr2+1
:       lda pieces+4,x
        bne :+
        dec pieces+5,x
:       dec pieces+4,x
        jmp @byte
@next:  txa
        clc
        adc #6
        tax
        cpx #END
        bne @piece
        rts
.endproc
