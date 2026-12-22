;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; load.s -- loads a file, with the drive's help (drive.s) or with the KERNAL,
; and unpacks it. The KERNAL may use its zero page and $0200-$03FF. Both the
; game and, with BOOT defined, the boot program (boot.s) have this.

        .setcpu "6502"
        .export _disk_boot, _disk_load, _disk_device
        .export _music_on, _disk_fast, kernal_in, kernal_out, send_name, raw
        .import unpack
        .importzp ptr1, ptr2, tmp1, tmp2, unp_src, unp_dst
.ifdef BOOT
        .import progress
.endif

SETMSG  = $FF90
VECTORS = $FD30
SETLFS  = $FFBA
SETNAM  = $FFBD
LOAD    = $FFD5
CLOCK   = $10                   ; $DD00: 1 = low
DATA    = $20
NAME    = 6                     ; characters of a file name

.segment "DATA"
_disk_device:   .byte 8
_disk_fast:     .byte $FF       ; 1: the drive has our code, 0: it can't, $FF: try it
_music_on: .byte 0              ; the bottom interrupt plays the music (music.s)
name:   .word 0
left:   .byte 0
head:   .byte 0

.segment "CODE"

; void disk_boot(void): first of all
.proc _disk_boot
        lda $BA
        cmp #8
        bcc :+
        cmp #12
        bcs :+
        sta _disk_device
:       rts
.endproc

; u8 __fastcall__ disk_load(const char *name): 0, or what went wrong. The
; file knows its place (tools/pack.py). Leaves the interrupts off; hw_init()
; starts the machine again
.proc _disk_load
        jsr raw
        beq :+
        rts
:       dec ptr1+1
        ldy #$FE                ; the last word: where it begins
        lda (ptr1),y
        sta ptr2
        iny
        lda (ptr1),y
        sta ptr2+1
        ldy #0                  ; the first word: where the data goes
        lda (ptr2),y
        sta unp_dst
        iny
        lda (ptr2),y
        sta unp_dst+1
        lda ptr2
        clc
        adc #2
        sta unp_src
        lda ptr2+1
        adc #0
        sta unp_src+1
        jsr unpack
        lda #0
        tax
        rts
.endproc

; the same, not unpacked; ptr1 = its end
.proc raw
        sta name
        stx name+1
        lda _music_on           ; the fast loader is not timed: it may play
        beq :+
        lda _disk_fast
        cmp #1
        beq @play
:       jsr quiet
@play:  lda name
        sta ptr1
        lda name+1
        sta ptr1+1
        lda _disk_fast
        cmp #1
        bne :+
        jsr send_name
        bcs :+
        jmp fast
gone:   lda name                ; nobody answers: with the KERNAL
        sta ptr1
        lda name+1
        sta ptr1+1
:       jsr kernal_in
        ldy #$FF
@len:   iny
        lda (ptr1),y
        bne @len
        tya
        ldx name
        ldy name+1
        jsr SETNAM
        lda #1
        ldx _disk_device
        ldy #1                  ; to the file's address
        jsr SETLFS
        lda #0
        jsr LOAD                ; X, Y: the end
        sei
        bcs kernal_out
        stx ptr1
        sty ptr1+1
        lda $90
        and #$BF                ; the end of the file is no error
.endproc                        ; falls through

; back to the game's memory; A stays
.proc kernal_out
        ldx #$35
        stx $01
        ldx #0
        tay                     ; the flags show it, too
        rts
.endproc

; no interrupts, no sprites, no sound
.proc quiet
        sei
        ldx #0
        stx $D01A
        stx $D015
        stx $D418
        dex
        stx $D019
        rts
.endproc

; the KERNAL's memory and variables as it wants them
.proc kernal_in
        jsr quiet
        ldx #0
        txa
@low:   sta $0200,x             ; with others in them it would wait for an
        sta $0300,x             ; RS-232 transfer
        inx
        bne @low
        ldx #$90
@zp:    sta $00,x
        inx
        cpx #$FB
        bne @zp
        lda #$36                ; the KERNAL in, BASIC out
        sta $01
        ldx #31                 ; the vectors. Not with RESTOR: it also
@vec:   lda VECTORS,x           ; writes them to $FD30, into HICODE2
        sta $0314,x
        dex
        bpl @vec
        lda #0
        jmp SETMSG
.endproc

; ---- the fast loader; what the drive does: drive.s
; Y = 0: waits for DATA low, $80: high. C set: nothing happens for 12 s
.proc await
        lda #0
        sta tmp1
        sta tmp2
        lda #12
        sta left
@look:  tya
        eor $DD00
        bpl @yes
        inc tmp1
        bne @look
        inc tmp2
        bne @look
        dec left
        bne @look
        lda #$FF                ; the menu tries to start it again
        sta _disk_fast
        ldx #0
        stx $DD00
        sec
        rts
@yes:   clc
        rts
.endproc

; the file ptr1. C set: nobody is there
.proc send_name
        lda #CLOCK
        sta $DD00
        ldy #0
        jsr await
        bcs @out
        lda #0
        sta $DD00
        ldy #$80
        jsr await
        bcs @out
        lda #NAME
        sta left
        ldy #0
        sty tmp2                ; the state of CLOCK
@byte:  lda (ptr1),y            ; filled up with 0
        beq :+
        iny
:       sta tmp1
        ldx #8
@bit:   lda tmp2
        lsr tmp1
        bcc :+
        ora #DATA
:       sta $DD00               ; the bit, then the edge
        eor #CLOCK
        sta $DD00
        and #CLOCK
        sta tmp2
        jsr nap
        jsr nap
        dex
        bne @bit
        dec left
        bne @byte
        stx $DD00
        ldx #40                 ; now it is busy
:       dex
        bne :-
        clc
@out:   rts
.endproc
nap:    rts

; the file comes. As raw does
.proc fast
        lda #0
        sta @to+2
@part:
.ifdef BOOT
        jsr progress
.endif
        ldy #$80
        jsr await
        bcs @gone
        jsr get
        sta head
        tax
        beq @ack
        inx
        bne :+
        lda #254
:       sta left
        lda @to+2
        bne @byte
        jsr get                 ; first of all its address
        sta @to+1
        jsr get
        sta @to+2
        dec left
        dec left
@byte:  jsr get
@to:    sta $FFFF
        inc @to+1
        bne :+
        inc @to+2
:       dec left
        bne @byte
@ack:   lda #CLOCK
        sta $DD00
        ldy #0
        jsr await
        bcs @gone
        lda #0
        sta $DD00
        ldx head
        inx
        beq @part
        lda @to+1
        sta ptr1
        lda @to+2
        sta ptr1+1
        lda #4                  ; "file not found"
        dex
        beq :+
        lda #0
:       ldx #0
        tay
        rts
@gone:  jmp raw::gone
.endproc

; a byte. It looks at DATA 22 cycles after the edge or later; the drive has
; its bit there after 17
.proc get
        ldx #CLOCK
        ldy #0
        lda #$80                ; the 1 falls out after 8 bits
        sta tmp1
@pair:  stx $DD00
        jsr nap
        nop
        nop
        nop
        lda $DD00
        sty $DD00
        asl a
        ror tmp1
        jsr nap
        lda $DD00
        asl a
        ror tmp1
        bcc @pair
        lda tmp1
        rts
.endproc
