;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; sfx.s -- the SID driver (sound64.h), after KOPS64's sfx.s.
; sfx_frame runs in the bottom interrupt, 50 times a second.

        .setcpu "6502"
        .export _sfx_at
        .import _cam_x
        .importzp _g_x
        .export _sfx_init, _sfx, sfx_frame
        .export _snd_engine, _snd_siren, _snd_fall, _snd_horn, _snd_new

SID     = $D400
V2      = SID + 7
V3      = SID + 14
FILTER  = SID + $16

.segment "BSS"
_snd_engine: .res 2
_snd_siren:  .res 2
_snd_fall:   .res 2
_snd_horn:   .res 2
_snd_new:    .res 1
run:    .res 8                  ; the driver's copy of the four above
R_ENGINE = 0
R_SIREN  = 2
R_FALL   = 4
R_HORN   = 6
req:    .res 2                  ; per voice (2, 3): effect + 1
left:   .res 2                  ; frames left
prio:   .res 2
fhi:    .res 2
wave:   .res 2
cut:    .res 1                  ; the filter's cutoff, voice 3 only
beat:   .res 1                  ; frame counter
tone:   .res 1                  ; voice 3: 0 none, 1 whistle, 2 horn
wail:   .res 1                  ; voice 1: 0 none, 1 engine, 2 siren

.segment "RODATA"
; effects in the order of sound64.h
;              MG  CAN  REL  BRK  HIT  SPL  SML  BIG  HUG  CRS  AMG  AAG  FLK  RIF  DIE
e_voice: .byte 0,   0,   0,   0,   0,   1,   1,   1,   1,   1,   0,   0,   1,   0,   0
e_prio:  .byte 2,   4,   5,   3,   3,   1,   3,   4,   5,   6,   1,   2,   2,   0,   1
e_wave:  .byte $81, $81, $41, $81, $81, $81, $81, $81, $81, $81, $81, $81, $81, $81, $11
e_ad:    .byte $04, $09, $04, $47, $06, $2A, $0B, $0B, $0C, $0C, $05, $1A, $09, $02, $49
e_sr:    .byte $00, $00, $00, $00, $00, $09, $09, $0A, $0B, $0B, $00, $00, $08, $00, $00
e_freq:  .byte $38, $12, $05, $38, $50, $48, $12, $08, $07, $08, $1C, $08, $11, $50, $26
e_sweep: .byte <-7, <-1, <-1, <-5, <-6, <-3,   0,   0,   0,   0, <-3,   0,   0, <-9, <-1
e_len:   .byte 3,  14,   4,   7,   8,  16,  24,  32,  50,  56,   4,  14,   8,   2,  16
e_cut:   .byte 0,   0,   0,   0,   0, $F0, $78, $60, $48, $68,   0,   0, $90,   0,   0
voff:    .byte  7, 14

.segment "CODE"

.segment "START"
; void sfx_init(void)
.proc _sfx_init
        ldx #$18
        lda #0
:       sta SID,x
        dex
        bpl :-
        ldx #wail-_snd_engine
:       sta _snd_engine,x
        dex
        bpl :-
        lda #$08                ; pulse widths
        sta SID+3
        sta V2+3
        lda #$04
        sta V3+3
        lda #$F4                ; voice 3 through the filter
        sta SID+$17
        lda #$1F                ; low pass, full volume
        sta SID+$18
        rts
.endproc

.segment "CODE"

; void __fastcall__ sfx(u8 id)
; void __fastcall__ sfx_at(u8 id): only when g_x is near the view
.proc _sfx_at
        pha
        lda _g_x                ; x - cam_x: -499 to 799
        clc
        adc #<499
        tay
        lda _g_x+1
        adc #>499
        tax
        tya
        sec
        sbc _cam_x
        tay
        txa
        sbc _cam_x+1
        cpy #<1299
        sbc #>1299
        pla
        bcc _sfx
        rts
.endproc

.proc _sfx
        tax
        ldy e_voice,x
        lda e_prio,x
        inx
        stx new
        ldx req,y               ; two in one frame: the more important one
        beq @take
        cmp e_prio-1,x
        bcc @drop
@take:  lda new
        sta req,y
@drop:  rts
.endproc

sfx_frame:
        inc beat
        lda _snd_new
        beq @voices
        ldx #7
@copy:  lda _snd_engine,x
        sta run,x
        dex
        bpl @copy
        inx                     ; once is enough
        stx _snd_new

@voices:
        ldx #1
@voice: ldy req,x
        beq @play
        lda left,x              ; does it replace the running one?
        beq @start
        lda e_prio-1,y
        cmp prio,x
        bcs @start
        lda #0
        sta req,x
        beq @play
@start: lda #0
        sta req,x
        lda e_prio-1,y
        sta prio,x
        lda e_len-1,y
        sta left,x
        lda e_freq-1,y
        sta fhi,x
        lda e_wave-1,y
        sta wave,x
        lda e_sweep-1,y
        sta sweep,x
        lda e_ad-1,y
        sta ad
        lda e_sr-1,y
        sta sr
        cpx #0
        beq :+
        lda e_cut-1,y
        sta cut
        lda #0
        sta tone
:       ldy voff,x
        lda #0
        sta SID+4,y
        lda ad
        sta SID+5,y
        lda sr
        sta SID+6,y
        lda #0
        sta SID,y
        lda fhi,x
        sta SID+1,y
        lda wave,x
        sta SID+4,y
        bne @next
@play:  lda left,x
        beq @next
        ldy voff,x
        lda fhi,x
        clc
        adc sweep,x
        sta fhi,x
        sta SID+1,y
        dec left,x
        bne @next
        lda wave,x              ; the gate off: release
        and #$FE
        sta SID+4,y
@next:  dex
        bmi :+
        jmp @voice
:

        ; voice 3 without an effect: the whistle or the horn
        lda left+1
        bne @boom
        ldx #R_HORN
        ldy #2
        lda run+R_HORN+1
        bne @tone
        ldx #R_FALL
        ldy #1
        lda run+R_FALL+1
        bne @tone
        lda tone
        beq @engine
        lda #0
        sta tone
        lda #$10
        sta V3+4
        bne @engine
@tone:  sta V3+1
        lda run,x
        sta V3
        cpy tone
        beq @engine
        sty tone
        lda #$FF
        sta FILTER
        lda #0
        sta V3+4
        lda #$22
        sta V3+5
        lda #$84
        sta V3+6
        lda #$41                ; the horn: pulse; the whistle: triangle
        cpy #2
        beq :+
        lda #$11
:       sta V3+4
        bne @engine
@boom:  lda cut                 ; an explosion grows dull
        sta FILTER
        cmp #$12
        bcc @engine
        sbc #2
        sta cut

@engine:
        lda run+R_SIREN+1
        beq @motor
        sta tmp
        lda beat                ; the rotor's flutter
        and #4
        beq :+
        lda #$60
:       clc
        adc run+R_SIREN
        sta SID
        lda tmp
        adc #0
        sta SID+1
        lda wail
        cmp #2
        beq @done
        lda #2
        sta wail
        lda #0
        sta SID+4
        lda #$44
        sta SID+5
        lda #$A6
        sta SID+6
        lda #$21
        sta SID+4
        bne @done
@motor: lda run+R_ENGINE+1
        beq @off
        sta SID+1
        lda run+R_ENGINE
        sta SID
        lda beat                ; the beat of the propeller
        and #7
        tax
        lda width,x
        sta SID+3
        lda wail
        cmp #1
        beq @done
        lda #1
        sta wail
        lda #0
        sta SID+4
        lda #$22
        sta SID+5
        lda #$66
        sta SID+6
        lda #$41
        sta SID+4
        bne @done
@off:   lda wail
        beq @done
        lda #0
        sta wail
        lda #$40
        sta SID+4
@done:  rts

.segment "RODATA"
width:  .byte 3, 4, 5, 6, 7, 6, 5, 4

.segment "BSS"
sweep:  .res 2
new:    .res 1
ad:     .res 1
sr:     .res 1
tmp:    .res 1
