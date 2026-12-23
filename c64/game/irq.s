;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; irq.s -- machine set-up, the 50 Hz interrupt, tick timing, input (hw.h)
;
; BASIC and the KERNAL stay off, so the interrupt comes through $FFFE.
; Hardware is read here, not in C: cc65 does not honour volatile.
;
; The split screen (PAL lines; after KOPS64's src/irq.s, Copyright (C) 2026
; Henri Koskela, where every write below was measured):
;    55..214  view, 24-row mode, YSCROLL = Y, matrix rows 0..20, with colour
;             changes from the split list
;   215..226  gap: invalid mode (black)
;   227..250  HUD, 25-row mode, YSCROLL = 3, matrix rows 21..23
;   line 215  YSCROLL = 7 + invalid mode forces a badline for every Y, so
;             the VIC has used exactly 21 rows when row 20 ends at 222.
;   line 221  YSCROLL = 3 (after 219, before 223, which would be badlines):
;             the next badline is 227, row 21.
;   end of line 226: valid mode, at a fixed cycle (dejitter_write).
; Polls wait for "line reached or passed", never for equality: with sprite
; DMA and a badline an equality poll can miss the line.
; Colour splits lie on the 5th line of a character row, so never on a
; badline: the write lands in the left border.
; $FFFF must be 0: the VIC shows it as the idle pattern above the first
; row. So the IRQ vector points to a jmp at $00FB.

        .setcpu "6502"
        .macpack longbranch
        .export _hw_init, _hw_sync, _hw_wait_tick, _tick_input, tick_input_done
        .export _late_ticks, _lost_frames, _hw_wait_flip, flip_free, frame_count
        .export _hw_wait_input, input_need, hw_drawn
        .export last_frame, flip_due, _in_late
        .export _pend, _flip_req, _view_on
        .exportzp _in_bits, _in_presses, _in_keys
        .import sfx_frame, music_frame, _music_on

BOTTOM_LINE = 252               ; the border has closed at 251
GAP_IRQ     = 213
GAP_START   = 215
HUD_TOP     = 227
MODE_INVALID = $78              ; ECM, BMM, DEN, 25 rows
MODE_VALID   = $18
FRAME4      = 78                ; a frame in 4 raster lines
SPARE       = 24                ; the picture is ready that much before it is due
SYNC_OFS    = 10                ; tuned in KOPS64: maps the timer to a delay
R2_FIX      = 2

; the parameter block (view.h); act is what the interrupt shows
P_D011   = 0
P_D016   = 1
P_D018   = 2
P_D021   = 3
P_D022   = 4
P_D023   = 5
P_NSPLIT = 6
P_LINE   = 7                    ; 6 splits: line and the three colours
P_S21    = 13
P_S22    = 19
P_S23    = 25
P_SPR_EN = 31
P_SPR_MSB = 32
P_SPR_BIG = 33
P_SPR_XY = 34                   ; sprites 0-7
P_SPR_MC = 50
P_SPR_COL = 51                  ; sprites 2-7
P_SIZE   = 57

.segment "ZPVARS": zeropage
_in_bits:    .res 1
_in_presses: .res 1
_in_keys:    .res 1
frame_count: .res 1
irq_joy:     .res 1             ; latched at 50 Hz
irq_presses: .res 1
irq_keys:    .res 1
tmp_keys:    .res 1
irq_vec:     .res 2             ; the next interrupt's handler
split_i:     .res 1
_flip_req:   .res 1             ; 1: show pend and the other buffer
view_active: .res 1

.segment "BSS"
last_frame:  .res 1             ; when this tick was due to start
flip_due:    .res 1             ; its picture: 2 frames later (view_flip)
_pend:       .res P_SIZE
act:         .res P_SPR_EN       ; no sprites: they go to the VIC at once
prev:        .res 1
_late_ticks: .res 1
_lost_frames: .res 1
_in_late:    .res 1
irq_late:    .res 1
input_need:  .res 1             ; from the input to the picture, in 4 raster lines
input_at:    .res 1             ; when it was read

.segment "CODE"

; u8 hw_init(void): 1 = PAL
.proc _hw_init
        sei
        lda #$7F                ; no CIA interrupts
        sta $DC0D
        sta $DD0D
        lda $DC0D
        lda $DD0D
        lda #$35                ; RAM, I/O
        sta $01
        lda #$4C                ; jmp irq at $00FB
        sta $FB
        lda #<irq
        sta $FC
        lda #>irq
        sta $FD
        lda #$FB
        sta $FFFE
        lda #0
        sta $FFFF
        lda #<irq_bottom
        sta irq_vec
        lda #>irq_bottom
        sta irq_vec+1
        lda #<nmi
        sta $FFFA
        lda #>nmi
        sta $FFFB
        lda #$FF                ; port A drives the keyboard columns
        sta $DC02
        lda #0
        sta $DC03
        sta $D015
        sta frame_count
        sta last_frame
        sta _late_ticks
        sta _lost_frames
        sta irq_joy
        sta irq_presses
        sta irq_keys
        sta _flip_req
        sta view_active
        lda $DD00
        and #$FC                ; VIC bank 3
        sta $DD00
        lda #0                  ; the old text screen becomes LOWBSS
        tax
@clear: sta $0200,x             ; and PAGE2
        sta $0300,x
        sta $0400,x
        sta $0500,x
        sta $0600,x
        sta $0700,x
        inx
        bne @clear

        ; the last raster line is $137 on PAL, $105 or $106 on NTSC
@low:   bit $D011
        bmi @low
@high:  bit $D011
        bpl @high
        ldx #0
@scan:  lda $D012
        bit $D011
        bpl @end
        cmp #$20
        bcc @scan
        ldx #1
        bne @scan
@end:   cpx #0
        beq @ntsc

        jsr raster_sync
        lda #BOTTOM_LINE
        sta $D012
        lda $D011
        and #$7F
        sta $D011
        lda #$FF
        sta $D019
        lda #$01
        sta $D01A
        cli
        ldx #0
        lda #1
        rts
@ntsc:  txa
        rts
.endproc

.segment "IRQCODE"

.macro same_page lbl, nxt
        .assert >(lbl) = >(nxt), lderror, "timed branch crosses a page"
.endmacro

; deltab[v] = jitter-compensation delay (0..31) for CIA1 timer value v (0..62).
; Page-aligned at the start of IRQCODE so "lda deltab,x" is always 4 cycles.
deltab:
        .repeat 63, V
        .byte (((V + SYNC_OFS) .mod 63) < 32) * ((V + SYNC_OFS) .mod 63) + (((V + SYNC_OFS) .mod 63) >= 32) * 31
        .endrepeat

; dejitter_write: JSR here right after a poll loop exits, Y = value for $D011.
; Reads the line position from CIA1 timer A, waits 0..31 cycles to cancel the
; polling jitter, then a fixed R2_FIX*2 cycles, and writes $D011. All callers
; share this code, so every call writes on the same cycle of its line. It sits
; right after deltab at the start of the page-aligned segment, so the NOP
; slide never crosses a page.
dejitter_write:
        ldx $dc04               ; cycle position in the line (counts down)
        lda deltab,x
        lsr a
        bcs :+                  ; +1 cycle when d is odd
:       eor #15                 ; skip 15-d/2 NOPs: executes d/2 NOPs
        sta *+5                 ; -> offset byte of the BVC below
        clv
        .byte $50, $00          ; bvc +offset (always taken)
        .assert >(*) = >(*+14), lderror, "NOP slide crosses a page"
        .res 15, $ea
        .repeat R2_FIX
        nop
        .endrepeat
        sty $d011
        rts

; raster_sync (KOPS64): starts CIA1 timer A with a period of one raster line
; at a fixed cycle, so $DC04 tells the cycle position in the line. The
; display and sprites are off meanwhile. PAL only.
raster_sync:
        lda $d015
        pha
        lda #0
        sta $d015
        lda $d011
        pha
        and #$6f                ; DEN off, RST8 bit 0
        sta $d011
        lda #62                 ; timer latch: 63-cycle period
        sta $dc04
        lda #0
        sta $dc05
        sta $dc0e               ; timer A stopped
@wa:    bit $d011               ; wait for line >= 256 ...
        bpl @wa
@wb:    bit $d011               ; ... then the start of the next frame (DEN off
        bmi @wb                 ;     for the whole frame -> no badlines)
        lda #2
@wc:    cmp $d012
        bne @wc
        ldx $d012
@loop:  stx prev                ; 4    64-cycle loop
        ldx $d012               ; 4
        txa                     ; 2
        sec                     ; 2
        sbc prev                ; 4
        cmp #2                  ; 2
        beq @found              ; 2 (3 when taken)
        ldy #8                  ; 2
@d:     dey                     ; 8*5-1 = 39
        bne @d
        same_page @d, *
        jmp @loop               ; 3
@found: same_page @found, @loop
        lda #$11                ; force load + start, continuous
        sta $dc0e
        pla
        sta $d011
        pla
        sta $d015
        rts

nmi:    rti

.proc irq
        pha
        txa
        pha
        tya
        pha
        lda $01                 ; the main program may have I/O banked out
        pha
        lda #$35
        sta $01
        lda #$FF
        sta $D019
        jmp (irq_vec)
.endproc

irq_exit:
        pla
        sta $01
        pla
        tay
        pla
        tax
        pla
        rti

; two lines above a colour split. next_irq put the values in: with many sprites
; on the line there is hardly time in the border, and the main program may have
; held the interrupt back
.proc irq_split
line:   ldy #0
c21:    ldx #0
c22:    lda #0
@wait:  cpy $D012
        bcs @wait
        same_page @wait, *
        stx $D021
        sta $D022
c23:    lda #0
        sta $D023
        cpy #GAP_IRQ-3          ; too late for a gap interrupt: go on there
        bcs irq_gap
        jsr next_irq
        jmp irq_exit
.endproc

; line 213: the gap and the HUD
.proc irq_gap
        lda act+P_D011
        and #7
        cmp #7
        bne @std
        ; line 215 is itself a badline: write at the end of line 214
        ldy #MODE_INVALID|7
        ldx #GAP_START-2
@w0:    cpx $D012
        bcs @w0
        same_page @w0, *
        jsr dejitter_write
        jmp @on
@std:   lda #MODE_INVALID|7
        ldx #GAP_START-1
@w1:    cpx $D012
        bcs @w1
        same_page @w1, *
        sta $D011
@on:    lda #$C0                ; hires, 38 columns
        sta $D016
        lda act+P_D018
        ora #$0C                ; the font at $F800
        sta $D018
        lda #0
        sta $D021
        lda #GAP_START+6
        ldx #<irq_row
        ldy #>irq_row
irq_next:                       ; A = its line, Y:X = the handler
        sta $D012
        stx irq_vec
        sty irq_vec+1
        jmp irq_exit
.endproc
irq_next = irq_gap::irq_next

; line 221: 220 to 222 is where YSCROLL can become 3 without a badline
.proc irq_row
        lda #MODE_INVALID|3
        sta $D011
        lda #HUD_TOP-3
        ldx #<irq_hud
        ldy #>irq_hud
        bne irq_next            ; always
.endproc

; line 224: a line early, for when the main program holds interrupts back
.proc irq_hud
        ldy #MODE_VALID|3
        ldx #HUD_TOP-2
@w4:    cpx $D012
        bcs @w4
        same_page @w4, *
        jsr dejitter_write
        lda #BOTTOM_LINE
        ldx #<irq_bottom
        ldy #>irq_bottom
        bne irq_next            ; always
.endproc

; ---- from here on nothing is timed
; line 252: a new frame. Flips the buffers, sets up the view, reads input.
.proc irq_bottom
        inc frame_count
        lda view_active
        jeq @input
        lda _flip_req           ; not before it is due: every tick
        jeq @noflip             ; shows for 2 frames
        lda frame_count
        sec
        sbc flip_due
        jmi @noflip
        ldx #P_NSPLIT           ; what the interrupts change on the way down
@copy:  lda _pend,x             ; must be put back in the second frame, too
        sta act,x
        dex
        bpl @copy
        ldx _pend+P_NSPLIT
        beq @sprites
@split: lda _pend+P_LINE-1,x
        sta act+P_LINE-1,x
        lda _pend+P_S21-1,x
        sta act+P_S21-1,x
        lda _pend+P_S22-1,x
        sta act+P_S22-1,x
        lda _pend+P_S23-1,x
        sta act+P_S23-1,x
        dex
        bne @split
@sprites:
        stx _flip_req
        ldx #15                 ; the sprites stay: once is enough
@xy:    lda _pend+P_SPR_XY,x
        sta $D000,x
        dex
        bpl @xy
        lda _pend+P_SPR_MSB
        sta $D010
        lda _pend+P_SPR_BIG
        sta $D017
        sta $D01D
        lda _pend+P_SPR_EN
        sta $D015
        lda _pend+P_SPR_MC
        sta $D01C
        ldx #5
@col:   lda _pend+P_SPR_COL,x
        sta $D029,x
        dex
        bpl @col
@noflip:
        lda act+P_D011
        sta $D011
        lda act+P_D016
        sta $D016
        lda act+P_D018
        sta $D018
        lda act+P_D021
        sta $D021
        lda act+P_D022
        sta $D022
        lda act+P_D023
        sta $D023
        lda #0
        sta split_i
        jsr next_irq
@input: jsr read_input
        lda _music_on           ; in the menu
        beq :+
        jsr music_frame
        jmp irq_exit
:       jsr sfx_frame
        jmp irq_exit
.endproc

; Sets the interrupt for the next colour split, or for the gap
.proc next_irq
        ldx split_i
        cpx act+P_NSPLIT
        bcs @gap
        inc split_i
        lda act+P_S21,x
        sta irq_split::c21+1
        lda act+P_S22,x
        sta irq_split::c22+1
        lda act+P_S23,x
        sta irq_split::c23+1
        ldy act+P_LINE,x
        dey
        sty irq_split::line+1
        dey
        sty $D012
        lda #<irq_split
        ldx #>irq_split
        bne @set
@gap:   lda #GAP_IRQ
        sta $D012
        lda #<irq_gap
        ldx #>irq_gap
@set:   sta irq_vec
        stx irq_vec+1
        rts
.endproc

; Joystick 2 and the keys of columns 5 and 7
.proc read_input
        lda #$FF
        sta $DC00
        lda $DC00
        eor #$FF
        and #$1F
        tax
        and #$10                ; count new fire presses, at most 2
        beq @nofire
        lda irq_joy
        and #$10
        bne @nofire
        lda irq_presses
        cmp #2
        bcs @nofire
        inc irq_presses
@nofire:
        stx irq_joy

        lda #$DF                ; column 5: + is row 0, - is row 3
        sta $DC00
        lda $DC01
        eor #$FF
        tay
        and #$01
        sta tmp_keys
        tya
        and #$08
        beq :+
        lda #$02
        ora tmp_keys
        sta tmp_keys
:       lda #$7F                ; column 7: SPACE row 4, C= row 5, STOP row 7
        sta $DC00
        lda $DC01
        eor #$FF
        tay
        and #$30
        lsr a
        lsr a
        ora tmp_keys
        sta tmp_keys
        tya
        and #$40                ; Q row 6
        ora tmp_keys
        sta tmp_keys
        tya
        bpl :+
        lda #$10
        ora tmp_keys
        sta tmp_keys
:       tya
        lsr a                   ; 1 row 0
        bcc :+
        lda #$20
        ora tmp_keys
        sta tmp_keys
:       lda tmp_keys
        sta irq_keys
        lda #$FF
        sta $DC00
        rts
.endproc

.segment "CODE"

; void view_on(void): from now on the interrupts split the screen
.proc _view_on
        lda #1
        sta view_active
        rts
.endproc

; void hw_sync(void)
.proc _hw_sync
        lda frame_count
        sta last_frame
        lda #2*FRAME4           ; no waiting before the first measurements
        sta input_need
        lda #0
        sta _late_ticks
        sta _lost_frames
        rts
.endproc

; void hw_wait_tick(void)
; The loop must not return to the entry: vicedrive.py has a breakpoint there.
; A tick is due 2 frames after the one before. When one misses that, its
; picture comes a frame late, but the next tick starts at once and mostly
; catches up: only its drawing must wait for the flip (hw_wait_flip).
.proc _hw_wait_tick
        lda frame_count
        sec
        sbc last_frame
        cmp #2
        bcc @wait
        inc _late_ticks
        ldx #1
        cmp #4
        bcc @late
        ldy irq_late            ; a whole tick behind: this one is not drawn
        inx
        cpy #2
        bne @late
        dex                     ; the last one was not either: the game
        sbc #2                  ; slows down
        clc
        adc _lost_frames
        sta _lost_frames
        lda frame_count
        sta last_frame
        stx irq_late
        rts
@late:  stx irq_late
        bne @next
@wait:  lda frame_count
        sec
        sbc last_frame
        cmp #2
        bcc @wait
        ldx #0
        stx irq_late
@next:  inc last_frame
        inc last_frame
        rts
.endproc

; void hw_wait_flip(void): the buffer drawn last is on the screen
; (here, too, the loop must not return to the entry)
_hw_wait_flip:
        nop
@loop:  lda _flip_req
        bne @loop
flip_free:
        rts

; void hw_wait_input(void): waits until the time left in the tick is what
; flying and drawing took lately, and a little more
.proc _hw_wait_input
        lda #2*FRAME4-SPARE
        sec
        sbc input_need
        bcs :+
        lda #0
:       sta input_at
@loop:  jsr tick_time
        cmp input_at
        bcc @loop
        sbc #SPARE              ; carry is set
        bcc :+
        cmp input_at            ; will this tick be late? Then it saves work
        bcc :+                  ; that only shows (in_late)
        lda irq_late
        bne :+
        inc irq_late
:       jsr tick_time
        sta input_at
        rts
.endproc

; the picture is ready (view_flip): how long did it take since the input?
.proc hw_drawn
        jsr tick_time
        sec
        sbc input_at
        bcs :+
        adc #FRAME4             ; read just before frame_count stepped
        sec
:       sbc input_need
        bcs @more
        lsr a                   ; less: forgets an eighth of the difference
        lsr a
        lsr a
        ora #$E0                ; still negative
        sec
@more:  adc input_need          ; rounded up
        sta input_need
        rts
.endproc

; A = the time since the tick was due, in 4 raster lines; 255 for 3 frames
; or more. For a few cycles at the end of a frame it can be a frame less.
.proc tick_time
        lda frame_count
        sec
        sbc last_frame
        cmp #3
        bcs @far
        tax
        lda $D011
        asl a
        lda $D012
        bcs @low                ; lines 256-311
        cmp #BOTTOM_LINE
        bcs @zero               ; 252-255
        adc #312-BOTTOM_LINE
        ror a
        lsr a
        adc frames4,x
        rts
@low:   adc #3                  ; and the carry
        lsr a
        lsr a
        .byte $2C
@zero:  lda #0
        clc
        adc frames4,x
        rts
@far:   lda #255
        rts
frames4: .byte 0, FRAME4, 2*FRAME4
.endproc

; void tick_input(void): the only place where input enters the game.
; The stick as it is now; fire as counted at 50 Hz, for the contacts' bounce.
; tools/vicedrive.py stops at tick_input_done and writes in_*.
.proc _tick_input
        sei
        lda $DC00
        eor #$FF
        and #$0F
        sta _in_bits
        lda irq_joy
        and #$10
        ora _in_bits
        sta _in_bits
        lda irq_presses
        sta _in_presses
        lda irq_keys
        sta _in_keys
        lda irq_late
        sta _in_late
        lda #0
        sta irq_presses
        cli
.endproc
tick_input_done:
        rts
