;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; sprites64.s -- the player's sprite frames (player64.h)
; $D000 32 body frames, $D800 32 detail frames (RAM under I/O),
; $F200 flip buffer: body and detail for screen A, then for screen B.
; Interrupts stay on while I/O is banked out: the handler takes care.

        .setcpu "6502"
        .export _sprites_start, _sprite_player, _spr_frame, _spr_flip, _spr_fx, _sprites_fx
        .import back

FLIP    = $F200
FLIPPTR = (FLIP - $C000) / 64

.segment "ZPVARS": zeropage
sp_src: .res 2
sp_dst: .res 1

.segment "BSS"
_spr_frame: .res 1
_spr_flip:  .res 1
_spr_fx:    .res 6
flipped:    .res 2              ; the frame in each buffer, $FF = none

.segment "RODATA"

rowsrc: .repeat 21, R
        .byte (20-R)*3, (20-R)*3+1, (20-R)*3+2
        .endrepeat

.segment "START"
; void sprites_start(void)
.proc _sprites_start
        lda #$FF
        sta flipped
        sta flipped+1
        lda #0                  ; detail: black, body: dark grey
        sta $D027
        lda #11
        sta $D028
        rts
.endproc

.segment "CODE"

; Copies a frame with its 21 rows in reverse order: x = 62..0
.proc fliprows
        sta @dst+1              ; low byte of the target in page FLIP
        ldx #62
@byte:  ldy rowsrc,x
        lda (sp_src),y
@dst:   sta FLIP,x
        dex
        bpl @byte
        rts
.endproc

; void sprite_player(void)
.proc _sprite_player
        lda _spr_flip
        bne @rolled
        lda _spr_frame
        clc
        adc #64+32              ; detail
        ldx back
        bne :+
        sta $C3F8
        sbc #31                 ; carry is clear: - 32
        sta $C3F9
        rts
:       sta $C7F8
        sbc #31
        sta $C7F9
        rts

@rolled:
        lda _spr_frame
        ldx back
        cmp flipped,x
        beq @ready
        sta flipped,x
        lsr a                   ; $D000 + frame * 64
        ror a
        ror a
        and #$C0
        sta sp_src
        lda _spr_frame
        lsr a
        lsr a
        ora #$D8
        sta sp_src+1
        lda #$34
        sta $01
        txa                     ; buffer 1 is 128 bytes further
        beq :+
        lda #$80
:       sta sp_dst
        jsr fliprows            ; detail
        lda sp_src+1
        and #$F7
        sta sp_src+1
        lda sp_dst
        ora #$40
        jsr fliprows            ; body
@io:    lda #$35
        sta $01
@ready: lda back
        bne :+
        lda #FLIPPTR
        sta $C3F8
        lda #FLIPPTR+1
        sta $C3F9
        rts
:       lda #FLIPPTR+2
        sta $C7F8
        lda #FLIPPTR+3
        sta $C7F9
        rts
.endproc

; void sprites_fx(void)
.proc _sprites_fx
        ldx #5
        lda back
        bne @b
@a:     lda _spr_fx,x
        sta $C3FA,x
        dex
        bpl @a
        rts
@b:     lda _spr_fx,x
        sta $C7FA,x
        dex
        bpl @b
        rts
.endproc
