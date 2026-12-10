;-------------------------------------------------------------------------------
; C64 DigiGoat runnable PRG frontend
;
; BASIC line "10 SYS2061", shows the info screen (RLE packed screen + colors),
; plays the music from a CIA timer interrupt, counts the play time and lets
; the user switch subtunes with +/- (or cursor left/right), 1-9 and SPACE.
; Optionally a piano keyboard shows the notes of all voices; it is updated in
; the main loop (never in the interrupt), so the music timing stays exact at
; every speed.
;
; Format of Magnus Lind's assembler from Exomizer (no SED/CLD mnemonics, so
; they are written as bytes).
;-------------------------------------------------------------------------------

        ;Defines will be inserted by the exporter here

srcptr          = $f7
dstptr          = $fb
rlecount        = $fd
rlevalue        = $fe

SCREEN          = $0400
COLORS          = $d800
KEYCOL          = $033c                 ;96 bytes: colour of every key (0 = off)
WHITECOL        = 1
BLACKCOL        = 0
RAINBOWROW      = COLORS + POS_RAINBOW

                .ORG ($0801)

                .BYTE ($0b,$08,$0a,$00,$9e,$32,$30,$36,$31,$00,$00,$00)

start:
                sei
                .BYTE ($d8)                     ;CLD
                ldx #$ff
                txs
                lda #$36                        ;BASIC ROM off, KERNAL on
                sta $01
                lda #$15                        ;Uppercase/graphics charset
                sta $d018
                lda #$80                        ;Disable SHIFT+C= case switch
                sta $0291
                lda #$01                        ;No cursor blinking
                sta $cc
                lda #$00                        ;Empty keyboard buffer
                sta $c6

        ;SID model: this PRG is made for the 6581. On an 8580 a "Guru
        ;Meditation" tells it first and waits for a key.

                jsr detectsid
                sty is6581
                cpy #$00
                bne sidok
                jsr guru
sidok:
                lda #BORDERCOL
                sta $d020
                lda #BGCOL
                sta $d021

        ;Unpack screen & colors

                lda #(screendata % 256)
                sta srcptr
                lda #(screendata / 256)
                sta srcptr+1
                lda #(SCREEN % 256)
                sta dstptr
                lda #(SCREEN / 256)
                sta dstptr+1
decode:
                jsr getbyte
                cmp #$ff
                bne decodeliteral
                jsr getbyte
                beq decodedone
                sta rlecount
                jsr getbyte
                sta rlevalue
decoderun:
                lda rlevalue
                jsr putbyte
                dec rlecount
                bne decoderun
                jmp decode
decodeliteral:
                jsr putbyte
                jmp decode
decodedone:

        ;Silence all SIDs in the standard area ($D400-$D7FF), then start

                lda #$00
                tax
clearsid2:
                sta $d400,x
                sta $d500,x
                sta $d600,x
                sta $d700,x
                inx
                bne clearsid2

        ;Show the detected SID model

                ldy is6581
                ldx #$03
sidtext:        lda txt8580,x
                cpy #$00
                beq sidtext2
                lda txt6581,x
sidtext2:       sta SCREEN+POS_SIDMODEL,x
                dex
                bpl sidtext

        ;Logo sprites

                ldx #$00
                ldy #$00
spriteinit:
                txa
                clc
                adc #(spritedata / 64)
                sta $07f8,x
                lda spritecolors,x
                sta $d027,x
                lda #LOGOX
                sta $d000,y
                lda #LOGOY
                sta $d001,y
                iny
                iny
                inx
                cpx #$07
                bne spriteinit
                lda #$00
                sta $d010
                sta $d01b
                sta $d01c
                lda #$7f
                sta $d017
                sta $d01d
                sta $d015

                lda #(irq % 256)
                sta $0314
                lda #(irq / 256)
                sta $0315
                lda #TIMERLO
                sta $dc04
                lda #TIMERHI
                sta $dc05
                lda #$81
                sta $dc0d
                lda #$11
                sta $dc0e
                lda #$00
                jsr setsong
                cli

        ;Main loop: key handling, piano keyboard & rainbow animation. Timed
        ;by the music calls of the interrupt: PIANODIV calls = one frame

mainloop:
                lda calls
                sec
                sbc lastcalls
                cmp #PIANODIV
                bcc mainkeys
                lda calls
                sta lastcalls
              .IF (PIANO != 0)
                jsr pianoupdate
              .ENDIF
                inc animcount
                lda animcount
                cmp #ANIMSTEPS
                bcc mainkeys
                lda #$00
                sta animcount
                jsr rotaterainbow
mainkeys:
                jsr $ffe4                       ;GETIN
                beq mainloop
                cmp #$2b                        ;+
                beq nextsong
                cmp #$1d                        ;Cursor right
                beq nextsong
                cmp #$2d                        ;-
                beq prevsong
                cmp #$9d                        ;Cursor left
                beq prevsong
                cmp #$20                        ;Space
                beq restartsong
                cmp #$31                        ;1-9
                bcc mainloop
                cmp #$3a
                bcs mainloop
                sbc #$30                        ;C = 0 -> A = key - $31
                cmp #NUMSONGS
                bcs mainloop
                jsr setsong
                jmp mainloop

nextsong:
                ldx cursong
                inx
                cpx #NUMSONGS
                bcc nextsongok
                ldx #$00
nextsongok:
                txa
                jsr setsong
                jmp mainloop

prevsong:
                ldx cursong
                dex
                bpl prevsongok
                ldx #NUMSONGS-1
prevsongok:
                txa
                jsr setsong
                jmp mainloop

restartsong:
                lda cursong
                jsr setsong
                jmp mainloop

        ;Start subtune A

setsong:
                sei
                sta cursong
                ldx #$00
                stx playing
                jsr MUSICINIT
                lda #$00
                sta frames
                sta frames+1
                sta seconds
                sta minutes
                jsr showtime

        ;Subtune number (2 decimal digits)

                lda cursong
                clc
                adc #$01
                ldx #$30
tensloop:
                cmp #10
                bcc tensdone
                sbc #10
                inx
                bne tensloop
tensdone:
                ora #$30
                sta SCREEN+POS_SUBTUNE+1
                stx SCREEN+POS_SUBTUNE

        ;Song length (5 screen codes per subtune)

                lda cursong
                asl
                asl
                adc cursong
                tax
                ldy #$00
lengthcopy:
                lda lengthtbl,x
                sta SCREEN+POS_LENGTH,y
                inx
                iny
                cpy #$05
                bne lengthcopy

                lda #$01
                sta playing
                cli
                rts

        ;Interrupt: play music, count play time

irq:
                lda playing
                beq irqskip
                jsr MUSICPLAY
                inc calls
                inc frames
                bne irqnohi
                inc frames+1
irqnohi:
                lda frames
                cmp #(CALLSPERSEC % 256)
                bne irqskip
                lda frames+1
                cmp #(CALLSPERSEC / 256)
                bne irqskip
                lda #$00
                sta frames
                sta frames+1
                .BYTE ($f8)                     ;SED
                lda seconds
                clc
                adc #$01
                cmp #$60
                bcc irqnomin
                lda minutes
                adc #$00                        ;C = 1 -> +1
                cmp #$a0
                bcc irqminok
                lda #$00
irqminok:
                sta minutes
                lda #$00
irqnomin:
                sta seconds
                .BYTE ($d8)                     ;CLD
                jsr showtime
irqskip:
                jmp $ea31

        ;Show play time MM:SS

showtime:
                lda minutes
                lsr
                lsr
                lsr
                lsr
                ora #$30
                sta SCREEN+POS_TIME
                lda minutes
                and #$0f
                ora #$30
                sta SCREEN+POS_TIME+1
                lda #$3a
                sta SCREEN+POS_TIME+2
                lda seconds
                lsr
                lsr
                lsr
                lsr
                ora #$30
                sta SCREEN+POS_TIME+3
                lda seconds
                and #$0f
                ora #$30
                sta SCREEN+POS_TIME+4
                rts

        ;Rotate the colors of the rainbow bar

rotaterainbow:
                lda RAINBOWROW
                pha
                ldx #$00
rotateloop:
                lda RAINBOWROW+1,x
                sta RAINBOWROW,x
                inx
                cpx #37
                bne rotateloop
                pla
                sta RAINBOWROW+37
                rts

              .IF (PIANO != 0)

        ;Piano keyboard. 1: colour of every key from the note and the gate
        ;of the voices (gate bit = waveform AND gate as written to the SID)

pianoupdate:
                lda #$00
                ldx #95
pclear:
                sta KEYCOL,x
                dex
                bpl pclear
                ldy #PIANOCHN-1
pchn:
                ldx pianochnofs,y
                lda PIANOWAVE,x
                and PIANOGATE,x
                lsr
                bcc pchnnext
                lda PIANONOTE,x
                cmp #96
                bcs pchnnext
                tax
                lda pianochncol,y
                sta KEYCOL,x
pchnnext:
                dey
                bpl pchn

        ;2. colours of the keys: two halves of 4 octaves

                lda #((COLORS+PIANOPOS1) % 256)
                ldx #((COLORS+PIANOPOS1) / 256)
                ldy #0
                jsr pianohalf
                lda #((COLORS+PIANOPOS2) % 256)
                ldx #((COLORS+PIANOPOS2) / 256)
                ldy #48

        ;A/X = colour RAM of the black key row, Y = first note of the half

pianohalf:
                sta pbstore+1
                stx pbstore+2
                clc
                adc #40
                sta pwstore+1
                txa
                adc #$00
                sta pwstore+2
                sty pnote
                lda #$00
                sta pcol
                sta pwhite
phloop:
                ldx pwhite
                lda pnote
                clc
                adc whitesemi,x
                tax
                lda KEYCOL,x
                bne phwset
                lda #WHITECOL
phwset:
                ldy pcol
pwstore:
                sta $ffff,y
                ldy pwhite
                lda hasblack,y
                beq phnoblack
                lda KEYCOL+1,x
                bne phbset
                lda #BLACKCOL                   ;= 0, always branches
                beq phbset
phnoblack:
                lda #BGCOL                      ;no black key: invisible
phbset:
                ldy pcol
pbstore:
                sta $ffff,y
                inc pcol
                inc pwhite
                lda pwhite
                cmp #$07
                bne phloop
                lda #$00
                sta pwhite
                lda pnote
                clc
                adc #12
                sta pnote
                lda pcol
                cmp #28
                bne phloop
                rts

whitesemi:      .BYTE (0,2,4,5,7,9,11)
hasblack:       .BYTE (1,1,0,1,1,1,0)
pnote:          .BYTE (0)
pcol:           .BYTE (0)
pwhite:         .BYTE (0)

              .ENDIF

        ;Unpacker helpers

getbyte:
                ldy #$00
                lda (srcptr),y
                inc srcptr
                bne getbyteok
                inc srcptr+1
getbyteok:
                cmp #$00                        ;Set flags from the value
                rts

putbyte:
                ldy #$00
                sta (dstptr),y
                inc dstptr
                bne putbytenohi
                inc dstptr+1
putbytenohi:
                lda dstptr
                cmp #((SCREEN + 1000) % 256)
                bne putbytedone
                lda dstptr+1
                cmp #((SCREEN + 1000) / 256)
                bne putbytedone
                lda #(COLORS % 256)
                sta dstptr
                lda #(COLORS / 256)
                sta dstptr+1
putbytedone:
                rts

        ;Logo sprites (generated by tools/mksprites.py): eighth note in
        ;front of the C64 rainbow

spritepad:
                .RES ((64 - (spritepad % 64)) % 64, 0)
spritedata:
        ;Sprite 0
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$10,$00,$00,$3c,$00,$00,$3e,$00,$00)
                .BYTE ($3f,$00,$00,$37,$00,$00,$33,$80,$00,$31,$80,$00,$30,$80,$00,$30)
                .BYTE ($80,$00,$30,$80,$00,$30,$00,$07,$b0,$00,$07,$f0,$00,$0f,$f0,$00)
                .BYTE ($07,$f0,$00,$07,$e0,$00,$01,$e0,$00,$00,$00,$00,$00,$00,$00,$00)
        ;Sprite 1
                .BYTE ($00,$00,$00,$00,$38,$00,$00,$6e,$00,$00,$43,$00,$00,$41,$80,$00)
                .BYTE ($40,$80,$00,$48,$c0,$00,$4c,$40,$00,$4e,$40,$00,$4b,$40,$00,$49)
                .BYTE ($40,$00,$49,$40,$0f,$c9,$c0,$08,$48,$00,$18,$08,$00,$10,$08,$00)
                .BYTE ($18,$08,$00,$08,$18,$00,$0e,$10,$00,$03,$f0,$00,$00,$00,$00,$00)
        ;Sprite 2
                .BYTE ($00,$7f,$80,$00,$c7,$00,$03,$80,$00,$0f,$80,$00,$3f,$80,$00,$3f)
                .BYTE ($80,$00,$7e,$00,$00,$78,$00,$00,$60,$00,$00,$40,$00,$00,$00,$00)
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
        ;Sprite 3
                .BYTE ($00,$00,$40,$00,$00,$e0,$00,$01,$f0,$00,$00,$f0,$00,$00,$40,$00)
                .BYTE ($00,$00,$01,$80,$00,$07,$80,$00,$1f,$80,$00,$3f,$80,$00,$ff,$00)
                .BYTE ($00,$7c,$00,$00,$70,$00,$00,$60,$00,$00,$00,$00,$00,$00,$00,$00)
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
        ;Sprite 4
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$08,$00,$00,$3c,$00)
                .BYTE ($00,$7c,$00,$00,$3e,$00,$00,$38,$00,$00,$20,$00,$04,$00,$00,$86)
                .BYTE ($00,$03,$84,$00,$00,$00,$00,$10,$00,$00,$60,$00,$00,$20,$00,$00)
                .BYTE ($20,$00,$00,$10,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
        ;Sprite 5
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$06,$00,$00,$1e,$00,$00,$3e,$00,$00)
                .BYTE ($3f,$00,$02,$3c,$00,$06,$38,$00,$07,$e0,$00,$07,$80,$00,$06,$00)
                .BYTE ($00,$04,$00,$00,$00,$00,$00,$00,$00,$04,$00,$00,$02,$00,$00,$00)
        ;Sprite 6
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
                .BYTE ($00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00)
                .BYTE ($00,$00,$00,$02,$00,$00,$06,$00,$00,$1e,$00,$00,$7e,$00,$01,$fc)
                .BYTE ($00,$03,$fc,$00,$07,$f0,$00,$0f,$c0,$00,$0f,$00,$01,$fe,$00,$00)

spritecolors:
                .BYTE (1,0,2,8,7,5,14)

        ;Variables

txt6581:        .BYTE ($36,$35,$38,$31)
        ;SID model test (the digi player detects it the same way):
        ;Y = 1: 6581, Y = 0: 8580

detectsid:
                lda #$00
                tax
clearsid:
                sta $d400,x
                sta $d500,x
                sta $d600,x
                sta $d700,x
                inx
                bne clearsid
                lda #$ff
sidwait:        cmp $d012
                bne sidwait
                sta $d412
                sta $d40e
                sta $d40f
                lda #$20
                sta $d412
                lda $d41b                       ;6581: 3, 8580: 2
                and #$01
                tay
                lda #$00
                sta $d412
                rts

        ;Guru Meditation: black screen, red text in a red frame that blinks,
        ;until a key is pressed (keyboard read directly, no interrupts yet)

guru:
                lda #$00
                sta $d020
                sta $d021
                ldx #$00
guruclr:        lda #$20
                sta SCREEN,x
                sta SCREEN+$100,x
                sta SCREEN+$200,x
                sta SCREEN+$2e8,x
                lda #$02
                sta COLORS,x
                sta COLORS+$100,x
                sta COLORS+$200,x
                sta COLORS+$2e8,x
                inx
                bne guruclr
                lda #$a0                        ;frame top and bottom: reverse spaces
                ldx #39
gurutop:        sta SCREEN,x
                sta SCREEN+360,x
                dex
                bpl gurutop
                lda #(SCREEN+40) % 256          ;rows 1-8: frame sides and text
                sta dstptr
                lda #(SCREEN+40) / 256
                sta dstptr+1
                lda #$08
                sta rlevalue
                ldx #$00
gururow:        ldy #$00
                lda #$a0
                sta (dstptr),y
                ldy #39
                sta (dstptr),y
                lda gurutext,x                  ;column, 0 = empty row
                inx
                cmp #$00
                beq gururow3
                tay
                lda gurutext,x                  ;length
                inx
                sta rlecount
gururow2:       lda gurutext,x
                sta (dstptr),y
                inx
                iny
                dec rlecount
                bne gururow2
gururow3:       jsr gurunextrow
                dec rlevalue
                bne gururow
                lda #$00
                sta gurureleased
                lda #$02
                sta gurucv
guruloop:
                ldy #25                         ;blink every 25 frames
gurufr:         lda #$ff
gurur1:         cmp $d012
                bne gurur1
gurur2:         cmp $d012
                beq gurur2
                lda #$00
                sta $dc00
                lda $dc01
                cmp #$ff
                beq gurunokey
                lda gurureleased                ;a key, after all were released
                bne gurudone
                beq gurunext
gurunokey:      lda #$01
                sta gurureleased
gurunext:       dey
                bne gurufr
                lda gurucv
                eor #$02
                sta gurucv
                jsr gurucol
                jmp guruloop
gurudone:       lda $dc01                       ;wait until the key is released
                cmp #$ff
                bne gurudone
                lda #$7f
                sta $dc00
                rts

gurucol:        ldx #39                         ;frame colour = A
gurucol1:       sta COLORS,x
                sta COLORS+360,x
                dex
                bpl gurucol1
                ldx #(COLORS+40) % 256
                stx dstptr
                ldx #(COLORS+40) / 256
                stx dstptr+1
                ldx #$08
gurucol2:       ldy #$00
                sta (dstptr),y
                ldy #39
                sta (dstptr),y
                pha
                jsr gurunextrow
                pla
                dex
                bne gurucol2
                rts

gurunextrow:    lda dstptr
                clc
                adc #40
                sta dstptr
                bcc gurunr2
                inc dstptr+1
gurunr2:        rts

txt8580:        .BYTE ($38,$35,$38,$30)
is6581:         .BYTE (1)
gurureleased:   .BYTE (0)
gurucv:         .BYTE (2)
gurutext:
                .BYTE ($00,$02,$23,$0e,$05,$17,$20,$13,$09,$04,$20,$38,$35,$38,$30,$20)
                .BYTE ($04,$05,$14,$05,$03,$14,$05,$04,$2c,$20,$02,$15,$14,$20,$14,$08)
                .BYTE ($09,$13,$20,$10,$12,$07,$05,$1d,$09,$13,$20,$0d,$01,$04,$05,$20)
                .BYTE ($06,$0f,$12,$20,$14,$08,$05,$20,$0f,$0c,$04,$20,$13,$09,$04,$20)
                .BYTE ($36,$35,$38,$31,$2e,$00,$07,$1a,$10,$12,$05,$13,$13,$20,$01,$0e)
                .BYTE ($19,$20,$0b,$05,$19,$20,$14,$0f,$20,$03,$0f,$0e,$14,$09,$0e,$15)
                .BYTE ($05,$2e,$00,$03,$22,$07,$15,$12,$15,$20,$0d,$05,$04,$09,$14,$01)
                .BYTE ($14,$09,$0f,$0e,$20,$23,$30,$30,$30,$30,$38,$35,$38,$30,$2e,$30)
                .BYTE ($30,$30,$30,$36,$35,$38,$31,$00)
cursong:        .BYTE (0)
playing:        .BYTE (0)
frames:         .BYTE (0,0)
seconds:        .BYTE (0)
minutes:        .BYTE (0)
animcount:      .BYTE (0)
calls:          .BYTE (0)
lastcalls:      .BYTE (0)

        ;Song length table and packed screen will be inserted here
