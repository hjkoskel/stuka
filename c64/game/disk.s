;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; disk.s -- the steps between two missions (disk.h); load.s loads. Between
; missions nothing of the game's variables is needed but for the results,
; which the debriefing reads before anything is loaded over them, and what
; lies in DATA. So the KERNAL may use its zero page and $0200-$03FF;
; everything is cleared before the next mission.

        .setcpu "6502"
        .export _flow_menu, _flow_load, flow_ready, _load_mission, _load_aircraft, _load_plane
        .export _aircraft_at_hand, _fighters_load, flow_split
        .export _menu_there, clear_to
        .import _disk_load, _music_on, raw
        .import _hw_init, _fd, _menu_main
        .import __START_SIZE__
        .import __BSS_RUN__
        .import unpack
        .importzp ptr1, ptr2, tmp1, tmp2, unp_src, unp_dst

WINDOW  = $A000
FD_SIZE = 51                    ; PlaneData (tables.h)
FSET    = WINDOW+110            ; mission64.h
FRAMES  = $E000                 ; the enemies' pictures; tools/mkset.py
WAIT    = $C400
SECOND  = $0380                 ; the packed second half, at most
SPARE   = 8
        .assert __START_SIZE__ <= $1000-SECOND, lderror, "no room for the enemies' pictures"

.segment "DATA"
_load_mission:  .byte "m1-01", 0, 0, 0          ; the menu fills them in
_load_aircraft: .byte "a00", 0
_load_plane:    .byte 0         ; the same as a number
_aircraft_at_hand: .byte $FF    ; its number, or $FF
menu_name: .byte "menu", 0
menu2_name: .byte "menu2", 0
menu3_name: .byte "menu3", 0
_menu_there: .byte 0            ; 1: boot.s has loaded it
start_name: .byte "start", 0
set_name: .byte "s1", 0
set_2nd: .word 0                ; where the second half waits

.segment "CODE"

; ptr2 = target page, X pages from ptr1
.proc pages
        ldy #0
@byte:  lda (ptr1),y
        sta (ptr2),y
        iny
        bne @byte
        inc ptr1+1
        inc ptr2+1
        dex
        bne @byte
        rts
.endproc

; before something else comes to $C800
no_music:
        lda #0
        sta _music_on
        sta $D418
        rts

; void flow_menu(void): the menu, until a mission is chosen
.proc _flow_menu
        lda _menu_there
        bne @first
        jsr no_music            ; its second part lies where the player is
@again: lda #<menu_name
        ldx #>menu_name
        jsr _disk_load
        bne @bad
        lda #<menu2_name
        ldx #>menu2_name
        jsr _disk_load
        bne @bad
        lda #<menu3_name        ; over the flight's arrays (cfg/stuka64.cfg)
        ldx #>menu3_name
        jsr _disk_load
        beq @here
@bad:   lda #2                  ; a red border: is the disk there?
        sta $D020
        bne @again
@first: lda #0
        sta _menu_there
@here:  sta $D020
        jsr _hw_init
        jmp _menu_main
.endproc

; u8 flow_load(void): loads what the menu chose. 0, or an error; the menu
; is gone then
.proc _flow_load
        lda #<start_name                ; the start-up code of a mission
        ldx #>start_name
        jsr _disk_load
        bne @bad
        lda _load_plane
        cmp _aircraft_at_hand
        beq @mission
        pha
        lda #$FF
        sta _aircraft_at_hand
        lda #<_load_aircraft
        ldx #>_load_aircraft
        jsr _disk_load
        tay
        beq @here
        pla
        tya
@bad:   rts
@here:  lda #<WINDOW
        sta ptr1
        lda #>WINDOW
        sta ptr1+1
        lda #0
        sta ptr2
        lda #$D0
        sta ptr2+1
        ldx #$34                        ; into the RAM under I/O
        stx $01
        ldx #16
        jsr pages
        ldx #$35
        stx $01
        ldy #FD_SIZE-1
:       lda (ptr1),y                    ; its numbers follow the pictures
        sta _fd,y
        dey
        bpl :-
        pla
        sta _aircraft_at_hand
@mission:
        lda #<_load_mission
        ldx #>_load_mission
        jsr _disk_load
        bne @out
        lda FSET                        ; are there enemies in the air?
        beq flow_ready
        and #$0F
        ora #$30
        sta set_name+1
        jsr no_music            ; the file is longer than the hidden screen
        lda #<set_name
        ldx #>set_name
        jsr raw
        beq flow_split
@out:   rts
.endproc

; the second half of their pictures, up to ptr1, waits behind the start-up
; code. tools/vicedrive.py goes on here, or at flow_ready, when it has put
; the files in place itself
.proc flow_split
        lda WAIT
        clc
        adc #<(WAIT+2)
        sta ptr2
        lda WAIT+1
        adc #>(WAIT+2)
        sta ptr2+1
        lda #>(FRAMES+$1000)
        sta unp_dst+1
        ldy #0
        sty unp_dst
@byte:  lda ptr1
        cmp ptr2
        bne :+
        lda ptr1+1
        cmp ptr2+1
        beq @done
:       lda ptr1
        bne :+
        dec ptr1+1
:       dec ptr1
        lda unp_dst
        bne :+
        dec unp_dst+1
:       dec unp_dst
        lda (ptr1),y
        sta (unp_dst),y
        jmp @byte
@done:  lda unp_dst
        sta set_2nd
        lda unp_dst+1
        sta set_2nd+1
.endproc                                ; falls through

; Clears the variables and starts the machine
flow_ready:
        sei
        jsr no_music
        tax
@low:   sta $0200,x
        sta $0300,x
        sta $0400,x
        sta $0500,x
        sta $0600,x
        sta $0700,x
        inx
        bne @low
        ldx #$1C                        ; ZPVARS
@zp:    sta $00,x
        inx
        cpx #$FB
        bne @zp
        lda #>WINDOW            ; and the C stack, which is empty now
        jsr clear_to
        jsr _hw_init
        lda #0
        tax
        rts

; clears the memory from the BSS up to page A
.proc clear_to
        sta tmp1
        lda #>__BSS_RUN__
        sta ptr1+1
        ldy #<__BSS_RUN__
        lda #0
        sta ptr1
@byte:  sta (ptr1),y
        iny
        bne @byte
        inc ptr1+1
        ldx ptr1+1
        cpx tmp1
        bne @byte
        rts
.endproc

; void fighters_load(void): the start-up code is done, now the enemies'
; pictures can have its memory
.proc _fighters_load
        lda FSET
        beq @clear
        lda #<(WAIT+2)
        ldx #>(WAIT+2)
        ldy #>FRAMES
        jsr @half
        lda set_2nd
        ldx set_2nd+1
        ldy #>(FRAMES+$800)
        cpx #>(FRAMES+$1000)
        beq @clear
        jsr @half
        lda #0                          ; it leaves out the last bytes
        ldx #SPARE-1
:       sta FRAMES+$1000-SPARE,x
        dex
        bpl :-
@clear: lda #0                          ; the hidden screen again
        tax
:       sta $C400,x
        sta $C500,x
        sta $C600,x
        sta $C648,x
        inx
        bne :-
        rts
@half:  sta unp_src
        stx unp_src+1
        sty unp_dst+1
        lda #0
        sta unp_dst
        jmp unpack
.endproc
