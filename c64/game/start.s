;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; start.s -- in place of cc65's crt0: the BASIC line, and what runs once. The
; program never ends, and prints nothing, so the memory and the screen of BASIC
; are not saved. boot/boot.s starts the game here, too (GAME).

        .setcpu "6502"
        .export __STARTUP__: absolute = 1       ; cc65's objects ask for them
        .export __LOADADDR__: absolute = 1
        .export __EXEHDR__: absolute = 1
        .import himem_copy, clear_to, _main
        .import __FLIGHT_START__
        .importzp sp

STACK   = $A000                 ; the C stack grows down from here

.segment "LOADADDR"
        .word $0801

.segment "EXEHDR"
        .word @end, 2026
        .byte $9E, "2061", 0
@end:   .word 0
        .assert * = $080D, lderror, "SYS 2061"

.segment "STARTUP"
        lda $01                 ; without BASIC
        and #$F8
        ora #$06
        sta $01
        ldx #$FF
        txs
        lda #<STACK
        sta sp
        lda #>STACK
        sta sp+1
        jsr himem_copy          ; from where the variables are, later
        lda #>__FLIGHT_START__  ; boot.s may have loaded the menu's third part
        jsr clear_to
        jmp _main
