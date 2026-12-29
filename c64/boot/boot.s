;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; boot.s -- the file "stuka64", the only one the KERNAL has to load. It checks
; for a PAL machine, starts the fast loader (load.s, drive.s), shows the
; picture, starts the menu's music and loads the game and the menu, which
; then find everything in place.
;
; Memory: this at $0801, until the game comes; the picture on its way at $4000,
; shown from $C000 (colours) and $E000 (bitmap); the menu's second part with
; the music at $C800; what loads the game at $C400. The game's file covers the
; place of the menu's third part ($9D00, cfg/stuka64.cfg): that comes first, and
; waits at $0400 (game/himem.s).

        .setcpu "6502"
        .export __LOADADDR__: absolute = 1
        .export progress
        .exportzp ptr1, ptr2, tmp1, tmp2
        .import _disk_boot, _disk_load, _disk_device, _disk_fast, _music_on
        .import _drive_start
        .import __CODE_LOAD__, __CODE_RUN__
        .include "game.inc"             ; where the game has its things; STEP

PICTURE = $4000                 ; tools/mkpicture.py
SCREEN  = $C000
BITMAP  = $E000
COLOURS = $D800
CHROUT  = $FFD2
GAME    = $080D
MENU3   = $9D00
WAIT    = $0400
ROW     = 24*40
CELLS   = 40

.segment "ZEROPAGE": zeropage
ptr1:   .res 2
ptr2:   .res 2
tmp1:   .res 1
tmp2:   .res 1
count:  .res 2

.segment "LOADADDR"
        .word $0801

.segment "BASIC"
        .word @end, 2026
        .byte $9E, "2061", 0
@end:   .word 0
        .assert * = GAME, lderror, "SYS 2061"

        sei
@low:   bit $D011               ; the last raster line is $137 on PAL, $105 or
        bmi @low                ; $106 on NTSC
@high:  bit $D011
        bpl @high
@scan:  lda $D012
        bit $D011
        bpl @ntsc
        cmp #$20
        bcc @scan

        ldx #0
        stx $D015
        stx $D020
        lda #$0B
        sta $D011
@copy:  .repeat 4, P
        lda __CODE_LOAD__+$100*P,x
        sta __CODE_RUN__+$100*P,x
        .endrepeat
        inx
        bne @copy
        lda #$7F                ; no CIA interrupts
        sta $DC0D
        sta $DD0D
        lda $DC0D
        lda $DD0D
        jmp start

@ntsc:  cli
        ldx #0
:       lda sorry,x
        beq @out
        jsr CHROUT
        inx
        bne :-
@out:   rts
sorry:  .byte 13, "stuka64 needs a pal c64", 13, 0

.segment "MENU"
.proc start
        jsr _disk_boot
        jsr _drive_start
        ldx #3
:       lda vectors,x
        sta $FFFA,x
        lda irq_v,x
        sta $FFFC,x
        dex
        bpl :-
        lda $DD00               ; VIC bank 3
        and #$FC
        sta $DD00
        lda #<pic_name
        ldx #>pic_name
        jsr _disk_load
        bne @music
        jsr show
@music: lda #<menu2_name
        ldx #>menu2_name
        jsr _disk_load
        bne @music
        lda _disk_fast          ; the KERNAL switches the interrupts as it likes
        cmp #1
        bne @game
        lda #0                  ; TUNE_MENU
        jsr G_music_start
        inc _music_on
        lda #$FB
        sta $D012
        lda $D011
        and #$7F
        sta $D011
        lda #$FF
        sta $D019
        lda #1
        sta $D01A
        cli
@game:  jmp load_game
vectors: .word nmi, 0
irq_v:  .word 0, irq
.endproc

.proc show
        ldx #0
        jsr part                ; the bitmap
        inx
        inx
        jsr part                ; the colours in the screen
        inx
        inx
        jsr part                ; and in the colour RAM
        lda PICTURE+10000
        sta $D021
        lda #$D8                ; multicolour
        sta $D016
        lda #$08
        sta $D018
        lda #$3B
        sta $D011
        rts
; X = 0, 2, 4
part:   lda from,x
        sta ptr1
        lda from+1,x
        sta ptr1+1
        lda to,x
        sta ptr2
        lda to+1,x
        sta ptr2+1
        lda size,x
        sta count
        lda size+1,x
        sta count+1
        ldy #0
@byte:  lda (ptr1),y
        sta (ptr2),y
        iny
        bne :+
        inc ptr1+1
        inc ptr2+1
:       lda count
        bne :+
        dec count+1
:       dec count
        lda count
        ora count+1
        bne @byte
        rts
from:   .word PICTURE, PICTURE+8000, PICTURE+9000
to:     .word BITMAP, SCREEN, COLOURS
size:   .word 8000, 1000, 1000
.endproc
pic_name: .byte "pic", 0
menu2_name: .byte "menu2", 0

; ---- at $C400
.segment "CODE"
.proc load_game
        inc bar
@menu3: lda #<menu3_name
        ldx #>menu3_name
        jsr _disk_load
        beq @keep
        lda #2                  ; a red border: is the disk there?
        sta $D020
        bne @menu3
@keep:  lda MENU3,x             ; X is 0
        sta WAIT,x
        lda MENU3+$100,x
        sta WAIT+$100,x
        lda MENU3+$1C0,x
        sta WAIT+$1C0,x
        inx
        bne @keep
@game:  lda #<game_name
        ldx #>game_name
        jsr _disk_load
        bne @bad
@menu:  lda #<menu_name
        ldx #>menu_name
        jsr _disk_load
        beq @go
        lda #2
        sta $D020
        bne @menu
@bad:   lda #2
        sta $D020
        bne @game
@go:    sei                     ; the game goes on where this ends
        ldx #0
        stx $D01A
        stx $D020
        lda #$0B
        sta $D011
        lda _disk_fast
        sta G_disk_fast
        lda _music_on
        sta G_music_on
        inc G_menu_there
        lda #$37
        sta $01
        lda _disk_device
        sta $BA
        jmp GAME
.endproc

irq:    pha
        txa
        pha
        tya
        pha
        lda #$FF
        sta $D019
        jsr G_music_frame
        pla
        tay
        pla
        tax
        pla
nmi:    rti

; a sector of the game or the menu is coming: the bar in the last row. Keeps X
.proc progress
        lda bar
        beq @out
        lda part
        clc
        adc #STEP
        sta part
        bcc @out
        ldy at
        cpy #CELLS
        bcs @out
        inc at
        lda #BAR
        sta SCREEN+ROW,y
@out:   rts
.endproc
BAR     = $77                   ; yellow

.segment "DATA"
bar:    .byte 0
part:   .byte 0
at:     .byte 0
game_name: .byte "game", 0
menu_name: .byte "menu", 0
menu3_name: .byte "menu3", 0
