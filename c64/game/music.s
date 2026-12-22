;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; music.s -- the music of the menus (C64PORTPLAN.md sections 12.3 and 29).
; It lies with the tunes (tools/mktunes.py tells their format) where a
; mission has its characters, as the second part of the menu. The bottom
; interrupt calls music_frame 50 times a second while _music_on is set, also
; while the fast loader works. No zero page: the pointers are in the code.

        .setcpu "6502"
        .export _music_start, music_frame
        .import tunes
        .import _music_on

SID     = $D400
REST    = $FF

.segment "MENU2"
pos:    .byte 0                 ; fraction of a unit of time
step:   .byte 0
drums:  .byte 0
beat:   .byte 0                 ; frames
units:  .byte 0                 ; a new unit begins in this frame
now:    .byte $FF               ; the tune
cnt:    .res 3                  ; per voice: units to the next event
off:    .res 3                  ; the gate goes off then
note:   .res 3
age:    .res 3                  ; frames since the note began
snare:  .byte 0                 ; its frame, 0: none
wide:   .res 3                  ; pulse width, low byte
wideh:  .res 3
ptr_l:  .res 3
ptr_h:  .res 3
first_l: .res 3                 ; the stream's beginning
first_h: .res 3
regs:   .byte 0, 7, 14
; copied from the tune
wave:   .res 3
ad:     .res 3
sr:     .res 3
width:  .res 3
speed:  .res 3
short:  .res 3
vib:    .byte 0, 40, 0, 40^$FF
arps:   .byte 0, 3, 4, 5
noise:  .byte $D0, $A8, $88, $70, $60, $58
; the octave from C-6 on
        .define F 17820, 18880, 20003, 21192, 22452, 23787, 25202, 26700, 28288, 29970, 31752, 33640
f_lo:   .lobytes F              ; Hz * 16777216 / 985248
f_hi:   .hibytes F

; void __fastcall__ music_start(u8 tune): $FF = silence. Goes on if it is
; the one that plays
.proc _music_start
        cmp now
        bne :+
        rts
:       sta now
        ldx #0
        stx _music_on           ; the interrupt leaves it alone now
        tay
        bmi @quiet
        asl a
        tay
        lda tunes,y
        sta @head+1
        lda tunes+1,y
        sta @head+2
        jsr @head
        sta step
        jsr @head
        sta drums
        jsr @head
        sta len+1
        jsr @head
        sta len+2
        ldy #0
@voice: jsr @head
        sta ptr_l,y
        sta first_l,y
        jsr @head
        sta ptr_h,y
        sta first_h,y
        jsr @head
        sta list_l,y
        jsr @head
        sta list_h,y
        iny
        cpy #3
        bne @voice
        ldy #0                  ; the sound of the voices follows
@sound: jsr @head
        sta wave,y
        iny
        cpy #18
        bne @sound
        ldx #2
@init:  lda #1
        sta cnt,x
        lda #0
        sta wide,x
        lda width,x
        sta wideh,x
        dex
        bpl @init
        lda #$FF                ; the first unit at once
        sta pos
        lda #0
        sta snare
        sta SID+$17
        inc _music_on
        rts
@quiet: ldx #$18
        lda #0
:       sta SID,x
        dex
        bpl :-
        rts
@head:  lda $FFFF
        inc @head+1
        bne :+
        inc @head+2
:       rts
.endproc
list_l: .res 3
list_h: .res 3

.proc music_frame
        lda #$0F
        sta SID+$18
        inc beat
        lda #0
        sta units
        lda pos
        clc
        adc step
        sta pos
        rol units
        ldx #2
@voice: lda units
        beq @sound
        dec cnt,x
        beq @event
        lda cnt,x
        cmp off,x
        bne @sound
        ldy regs,x              ; let go
        lda wave,x
        and #$FE
        sta SID+4,y
        cpx #2
        bne @sound
        lda drums
        sta snare
        bpl @sound              ; always
@event: jsr next
@sound: inc age,x
        bne :+
        dec age,x
:       cpx #2
        bne @tone
        ldy snare
        beq @tone
        cpy #6
        bcs @hush
        lda noise-1,y
        sta SID+14+1
        lda #$81
        sta SID+14+4
        inc snare
        bne @next               ; always
@hush:  lda #$80
        sta SID+14+4
        lda #0
        sta snare
@tone:  lda note,x
        cmp #REST
        beq @next
        jsr pitch
@next:  dex
        bpl @voice
        rts
.endproc

; the next event of voice X
.proc next
        lda ptr_l,x
        sta @get+1
        lda ptr_h,x
        sta @get+2
@get:   lda $FFFF
        cmp #$FF
        bne :+
        lda first_l,x
        sta ptr_l,x
        lda first_h,x
        sta ptr_h,x
        bne next                ; always
:       inc ptr_l,x
        bne :+
        inc ptr_h,x
:       pha
        and #$0F
        tay
        jsr len
        sta cnt,x
        ldy short,x
        beq @long
        lsr a
        bne :+                  ; always
@long:  lda #1
:       sta off,x
        lda list_l,x
        sta @list+1
        lda list_h,x
        sta @list+2
        pla
        lsr a
        lsr a
        lsr a
        lsr a
        tay
@list:  lda $FFFF,y
        sta note,x
        ldy regs,x
        cmp #REST
        beq @rest
        lda #0
        sta age,x
        cpx #2
        bne :+
        sta snare
:       lda wave,x
        and #$FE
        sta SID+4,y
        lda ad,x
        sta SID+5,y
        lda sr,x
        sta SID+6,y
        jsr pitch
        ldy regs,x
        lda wave,x
        sta SID+4,y
        rts
@rest:  lda wave,x
        and #$FE
        sta SID+4,y
        rts
.endproc
len:    lda $FFFF,y
        rts

; the pitch and the pulse width of voice X in this frame
.proc pitch
        lda note,x              ; an arpeggio?
        rol a
        rol a
        rol a
        and #3
        tay
        lda beat
        and #2
        bne :+
        ldy #0
:       lda note,x
        and #$3F
        clc
        adc arps,y
        ldy #5                  ; from octave 6 down
@oct:   cmp #12
        bcc @found
        sbc #12
        dey
        bpl @oct
@found: sty tmp                 ; octaves to go down
        tay
        lda f_lo,y
        sta lo
        lda f_hi,y
        ldy tmp
        beq @there
@down:  lsr a
        ror lo
        dey
        bne @down
@there: sta hi
        cpx #0                  ; long notes of the melody tremble
        bne @out
        lda age,x
        cmp #14
        bcc @out
        lda beat
        lsr a
        and #3
        tay
        lda vib,y
        bmi @less
        clc
        adc lo
        sta lo
        bcc @out
        inc hi
        bne @out                ; always
@less:  clc
        adc lo
        sta lo
        bcs @out
        dec hi
@out:   ldy regs,x
        lda lo
        sta SID,y
        lda hi
        sta SID+1,y
        lda wide,x
        clc
        adc speed,x
        sta wide,x
        sta SID+2,y
        lda wideh,x
        adc #0
        and #$0F
        sta wideh,x
        sta SID+3,y
        rts
.endproc
tmp:    .byte 0
lo:     .byte 0
hi:     .byte 0
