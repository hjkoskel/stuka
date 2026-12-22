;
; Stuka64 - Stuka for the PAL Commodore 64.
; Copyright (C) 2026  Stuka authors
; Licensed under the GNU GPL version 3 or later; see COPYING.
;
; drive.s -- the fast loader (C64PORTPLAN.md section 14.4): the part that runs
; in a 1541, 1570 or 1571, and what puts it there and ends it. The C64's
; other half is in load.s. All of this comes with the menu; the boot program
; (boot.s, BOOT defined) has a copy without the saving.
;
; Only the lines CLOCK and DATA are used, so other drives on the bus sleep on.
; The C64 owns CLOCK; every edge of it stands for one bit on DATA, so the
; C64 may be as late as it likes (interrupts, sprites), only never too early.
;
;   C64: CLOCK low        "listen"            drive: DATA low, and as soon as
;        CLOCK high       "I saw it"                 CLOCK is high: DATA high
;   C64: 6 bytes, the name of a file; one that begins with 0 ends it all
;   then for every sector:
;   drive: DATA low       "busy", then high   "ready"
;          a byte: 255 = 254 bytes, and there is more; 1-254: the last ones;
;          0: an error. Then the bytes, bit 0 first, a 1 as a low DATA
;   C64: CLOCK low after the last bit; the drive answers with DATA low

        .setcpu "6502"
        .macpack longbranch
        .export _drive_start
.ifndef BOOT
        .export _drive_stop, _save_read, _save_write
.endif
        .import kernal_in, kernal_out, raw, send_name, _disk_fast, _disk_device
        .import __DRIVE_LOAD__, __DRIVE_RUN__, __DRIVE_SIZE__
        .importzp ptr1, ptr2, tmp1, tmp2
        .assert ptr2 = ptr1+2, lderror, "in this order"

; ---- in the drive
IEC     = $1800                 ; 0 DATA in, 1 DATA out, 2 CLOCK in; 1 = low
JOB     = $00                   ; for buffer 0 at $0300
TRACK   = $06
SECTOR  = $07
ID      = $12                   ; the disk's
MOTOR   = $20                   ; 0: off
HEAD    = $22                   ; the track it is on
BUFFER  = $0300
name    = $0A                   ; to $0F: jobs of buffers that nobody uses
byte    = $10
left    = $11
tries   = $14
MANY    = 64
NUMBERS = $0400                 ; the directory: a number for the name, low and
TRACKS  = $0480                 ; high; the first sector
SECTORS = $04C0
NAME    = 6

.segment "DRIVE"
.proc boot
idle:   lda $1C00               ; the light out
        and #$F7
        sta $1C00
        ldy #0
        sty IEC
        cli                     ; the ROM stops the motor
@up:    lda IEC
        and #4
        bne @up
@down:  lda IEC
        and #4
        beq @down
        sei
        lda #2
        sta IEC
@heard: lda IEC
        and #4
        bne @heard
        sty IEC
        ldx #0                  ; the name
@byte:  ldy #4
@bits:  lda IEC
        and #4
        beq @bits
        lda IEC
        lsr a
        ror name,x
:       lda IEC
        and #4
        bne :-
        lda IEC
        lsr a
        ror name,x
        dey
        bne @bits
        inx
        cpx #NAME
        bne @byte
        lda #2
        sta IEC                 ; busy
        lda name
        bne :+
        sta IEC
        cli
        rts                     ; the DOS goes on
:       lda $1C00
        ora #8
        sta $1C00

        jsr hash
        stx looked              ; 255
        lda files
        beq @again
@find:  ldx files
@look:  dex
        jmi @missing
        lda NUMBERS,x
        cmp wanted
        bne @look
        lda NUMBERS+MANY,x
        cmp wanted+1
        bne @look
        lda TRACKS,x
        pha
        lda SECTORS,x
        tax
        pla
        jsr read
        jcs error
        lda ID                  ; still the same disk?
        cmp id
        bne @again
        lda ID+1
        cmp id+1
        jeq file
@again: lda #0                  ; the directory, once: where the files begin
        sta files
        lda #18
        ldx #1
@dir:   jsr read
        jcs error
        ldy #0
@entry: sty left
        ldx #0
:       lda BUFFER+5,y
        sta name,x
        iny
        inx
        cpx #NAME
        bne :-
        ldy left
        ldx files
        cpx #MANY
        beq @next
        lda BUFFER+2,y
        cmp #$82                ; a closed PRG
        bne @next
        lda BUFFER+3,y
        sta TRACKS,x
        lda BUFFER+4,y
        sta SECTORS,x
        lda wanted
        pha
        lda wanted+1
        pha
        jsr hash
        ldx files
        sta NUMBERS+MANY,x
        lda wanted
        sta NUMBERS,x
        pla
        sta wanted+1
        pla
        sta wanted
        inc files
@next:  lda left
        clc
        adc #32
        tay
        bne @entry
        ldx BUFFER+1
        lda BUFFER
        bne @dir
        lda ID
        sta id
        lda ID+1
        sta id+1
        inc looked              ; but only once
        jeq @find
@missing:
        lda #0                  ; maybe on the next disk
        sta files
error:  lda #0
        jsr ready
        jsr send
        jsr done
        jmp idle

; wanted = a number for the name, A its high byte; X = 255.
; tools/mkdisk.py sees to it that they differ
hash:   ldx #NAME-1
        lda #0
        sta wanted
        sta wanted+1
@char:  lda wanted
        asl a
        adc #0
        ldy name,x
        bne :+
        ldy #$A0
:       sty byte
        eor byte
        sta wanted
        clc
        adc wanted+1
        sta wanted+1
        dex
        bpl @char
        rts

next:   jsr read
        jcs error
file:   ldx #255                ; 254 bytes, and more
        lda BUFFER
        bne :+
        ldx BUFFER+1            ; the last one of the last sector
        dex
:       txa
        jsr ready
        jsr send
        lda BUFFER
        bne :+
        ldx BUFFER+1
        inx
        stx left
        lda #0
        beq :++
:       lda #0
        sta left
:       ldx #2
@send:  lda BUFFER,x
        jsr send
        inx
        cpx left
        bne @send
        jsr done
        ldx BUFFER+1
        lda BUFFER
        bne next
        jmp idle

wanted: .res 2
files:  .byte 0                 ; how many; 0: not read yet
id:     .res 2                  ; of the disk
looked: .res 1

; ready to send
ready:  ldy #0
        sty IEC
        rts

; the C64 has the last bit; busy from now on
done:   lda IEC
        and #4
        beq done
        lda #2
        sta IEC
:       lda IEC
        and #4
        bne :-
        rts

; the byte A. X stays. At least 25 cycles per bit; the bit is there at most 17
; cycles after the edge
send:   eor #$FF
        sec                     ; bit 0 to C; the 1 behind bit 7 ends it
        ror a
        sta byte
@pair:  lda #0
        rol a
        asl a
        tay
:       lda IEC
        and #4
        beq :-
        sty IEC
        lsr byte
        lda #0
        rol a
        asl a
        tay
:       lda IEC
        and #4
        bne :-
        sty IEC
        lsr byte
        bne @pair
        rts

; track A, sector X to BUFFER; C set: it can't be read. The ROM's own job for
; that takes a sector only if it comes by 20 to 60 ms later, and it would miss
; ours by a hair every time; so the ROM only moves the head
read:   sta TRACK
        stx SECTOR
        lda #9
        sta tries
        lda MOTOR
        beq @seek               ; it stands still
        lda TRACK
        cmp HEAD
        beq @read
@seek:  lda #$B0                ; it notes the disk's ID, too
        jsr job
        bcs @bad
@read:  lda #$80
        sta JOB
        lda $1C0C
        ora #$0E
        sta $1C0C
        jsr rom
        lda JOB
        cmp #2
        bcc @out
@bad:   dec tries
        beq @out                ; C is set
        lda tries
        cmp #4
        bne @seek
        lda #$C0                ; to track 1 and back
        jsr job
        jmp @seek
@out:   rts

rom:    tsx                     ; it ends, for good or bad, as if this had
        stx $49                 ; been the interrupt's call: with RTS
        lda #0
        sta $3F                 ; buffer 0
        jsr $F393
        jmp $F4D1

; C set: it went wrong
job:    sta JOB
        lda #1                  ; the ROM looks for jobs every 15 ms: now
        sta $1C05
        lda #$3A
        sta $1C07
        cli
:       lda JOB
        bmi :-
        sei
        cmp #2
        rts
.endproc

; ---- in the C64
LISTEN  = $FFB1
SECOND  = $FF93
CIOUT   = $FFA8
UNLSN   = $FFAE
TALK    = $FFB4
TKSA    = $FF96
ACPTR   = $FFA5
UNTLK   = $FFAB
STATUS  = $90
PART    = 32                    ; bytes per command

.segment "MENU"
command: .byte "m-"
ask:    .byte "r", $B0, $F2, 3  ; the ROM's search for jobs begins with these
there:  .byte $BA, $86, $49
.ifndef BOOT
nothing: .byte 0
save_name: .byte "save", 0
dos:    .byte "i0", 0, "s0:save", 0     ; the drive has to read the BAM again: our
                                ; code lay there. Then the old file goes
.endif
SAVE    = $FFD8
SETLFS  = $FFBA
SETNAM  = $FFBD
SAVE_AT = $C400                 ; save.h
SAVE_LEN = 369

; begins the command "m-" A
.proc begin
        pha
        lda _disk_device
        jsr LISTEN
        lda #$6F
        jsr SECOND
        lda command
        jsr CIOUT
        lda command+1
        jsr CIOUT
        pla
        jmp CIOUT
.endproc

; void drive_start(void): disk_fast = 1 if the drive can do it, else 0.
; hw_init() must follow
.proc _drive_start
        jsr kernal_in
        lda #0
        sta _disk_fast
        lda ask
        jsr begin
        ldx #1
:       lda ask,x
        stx tmp1
        jsr CIOUT
        ldx tmp1
        inx
        cpx #4
        bne :-
        jsr UNLSN
        lda STATUS
        jne @no
        lda _disk_device
        jsr TALK
        lda #$6F
        jsr TKSA
        lda #0
        sta tmp1
        sta tmp2
@same:  jsr ACPTR
        ldx tmp1
        eor there,x
        ora tmp2
        sta tmp2
        inc tmp1
        cpx #2
        bne @same
        jsr UNTLK
        lda tmp2
        jne @no
        lda #<__DRIVE_LOAD__    ; the code, in parts
        sta ptr1
        lda #>__DRIVE_LOAD__
        sta ptr1+1
        lda #<__DRIVE_RUN__
        sta ptr2
        lda #>__DRIVE_RUN__
        sta ptr2+1
@part:  lda #'w'
        jsr begin
        lda ptr2
        jsr CIOUT
        lda ptr2+1
        jsr CIOUT
        lda #PART
        jsr CIOUT
        ldy #0
:       sty tmp1
        lda (ptr1),y
        jsr CIOUT
        ldy tmp1
        iny
        cpy #PART
        bne :-
        jsr UNLSN
        ldx #2
:       lda ptr1,x
        clc
        adc #PART
        sta ptr1,x
        bcc :+
        inc ptr1+1,x
:       dex
        dex
        bpl :--
        lda ptr2
        cmp #<(__DRIVE_RUN__+__DRIVE_SIZE__)
        lda ptr2+1
        sbc #>(__DRIVE_RUN__+__DRIVE_SIZE__)
        bcc @part
        lda #'e'
        jsr begin
        lda #<__DRIVE_RUN__
        jsr CIOUT
        lda #>__DRIVE_RUN__
        jsr CIOUT
        jsr UNLSN
        ldx #0                  ; 50 ms: it waits for a quiet CLOCK first
        ldy #40
:       dex
        bne :-
        dey
        bne :-
        inc _disk_fast
@no:    jmp kernal_out
.endproc

.ifndef BOOT
; void drive_stop(void): gives the drive back to its ROM, for saving
.proc _drive_stop
        lda _disk_fast
        cmp #1
        bne :+
        lda #<nothing
        sta ptr1
        lda #>nothing
        sta ptr1+1
        jsr send_name
        lda #$FF                ; drive_start() again after that
        sta _disk_fast
:       rts
.endproc

; u8 save_read(void)
.proc _save_read
        lda #<save_name
        ldx #>save_name
        jmp raw
.endproc

; u8 save_write(void): 0 if the drive says that all is well
.proc _save_write
        jsr _drive_stop
        jsr kernal_in
        ldx #0
@next:  stx tmp1
        lda _disk_device
        jsr LISTEN
        lda #$6F
        jsr SECOND
        ldx tmp1
@char:  lda dos,x
        beq @sent
        stx tmp1
        jsr CIOUT
        ldx tmp1
        inx
        bne @char
@sent:  inx
        stx tmp1
        jsr UNLSN
        ldx tmp1
        cpx #11
        bcc @next
        lda #1
        ldx _disk_device
        ldy #0
        jsr SETLFS
        lda #4
        ldx #<save_name
        ldy #>save_name
        jsr SETNAM
        lda #<SAVE_AT
        sta ptr1
        lda #>SAVE_AT
        sta ptr1+1
        lda #ptr1
        ldx #<(SAVE_AT+SAVE_LEN)
        ldy #>(SAVE_AT+SAVE_LEN)
        jsr SAVE
        bcs @out
        lda _disk_device        ; "00, OK,00,00"
        jsr TALK
        lda #$6F
        jsr TKSA
        jsr ACPTR
        sta tmp1
        jsr ACPTR
        ora tmp1
        and #$0F
        sta tmp1
@rest:  jsr ACPTR
        lda STATUS
        beq @rest
        jsr UNTLK
        lda tmp1
@out:   jmp kernal_out
.endproc
.endif
