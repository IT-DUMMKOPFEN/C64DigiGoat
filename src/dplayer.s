;-------------------------------------------------------------------------------
; C64 DigiGoat digi player: 4 bit samples via the volume register $D418
;
; Runs together with the multi-SID GoatTracker playroutine (mplayer.s) in its
; "register buffer" layout: SID 1 is played from ghostregs+$00, the digi track
; is voice 1 of the ghost SID 2 at ghostregs+$20 (it never reaches a chip).
;
;   dg_init   (from mt_init)     NMI vectors, CIA 2 timer A stopped
;   dg_copy   (start of mt_play) applies the decisions of the last frame and
;                                copies the SID 1 registers
;   dg_frame  (end of mt_play)   watches the ghost voice: test bit = new note
;                                (AD = sample), gate off = stop, frequency =
;                                NMI rate (K / frequency)
;   dg_nmi    CIA 2 timer A NMI, 2 samples per byte (low nibble first)
;
;
; The samples are stored with the full 4 bit range (0-15). The range is chosen
; per sample when it starts (DG_DEPTH: 0 = auto, 1 = clean, 2 = full): clean
; plays (n >> 1) + 8 (the NMI patches in an extra LSR), so the SID voices keep
; at least half their volume; auto plays full while the sample is boosted and
; clean otherwise. The same data works on both SID models.
;
; AD bits 5-7 of a digi instrument mute SID voices 1-3 while its sample plays
; (control register: test bit on, waveform off, gate unchanged), so that the
; $D418 writes do not modulate the music.
;
; The NMI vector is set at $0318 (KERNAL on) and $FFFA (KERNAL off).
; DG_BOOST: 0 = classic, 1 = boost, 2 = auto. dg_init detects the SID model.
; In boost mode voice 3 is held at a constant level while a sample plays (test
; bit, sustain F), so that the volume changes are audible on the 8580 too: the
; 8580 gets level 0 (triangle + test), which adds to its own offset, the 6581
; the full level (pulse + test). Auto boosts only on the 8580 and only while
; voice 3 is free: a sample that starts while voice 3 has its gate on plays
; classic, and when voice 3 gets a note during a boosted sample, the voice is
; given back at once (gate off for one frame, so the note starts with its
; attack) and the rest of the sample plays classic.
;
; NOTE: Like the GoatTracker playroutine this code does not fall under the GPL.
; Use it, or song binaries created from it, freely for any purpose.
;-------------------------------------------------------------------------------

dg_init:        pha
                lda dg_detected                 ;SID model detection (once)
                bne dg_initdone
                php
                sei
                lda #$ff                        ;not on a badline: the timing
dg_initwait:    cmp $d012                       ;between the writes and the
                bne dg_initwait                 ;read decides
                sta $d412
                sta $d40e
                sta $d40f
                lda #$20
                sta $d412
                lda $d41b                       ;6581: 3, 8580: 2
                plp
                and #$01
                eor #$01
                sta dg_is8580
                ldx #$49
                tay
                beq dg_init6581
                ldx #$19
dg_init6581:    stx dg_wave
              .IF (DG_BOOST == 2)
                asl                             ;8580: 2 = boost while voice 3 is free
                sta dg_bmode
              .ENDIF
              .IF (DG_BOOST != 2)
                lda #DG_BOOST
                sta dg_bmode
              .ENDIF
                lda #$00
                sta $d412
                lda #$01
                sta dg_detected
dg_initdone:    lda #$7f
                sta $dd0d
                lda #$00
                sta $dd0e
                sta dg_boostf
                sta dg_v3drop
                jsr dg_mode
                lda #$00
                sta dg_active
                sta dg_pend
                sta dg_prevctrl
                sta dg_running
                lda $dd0d
                lda #(dg_nmi % 256)
                sta $0318
                sta $fffa
                lda #(dg_nmi / 256)
                sta $0319
                sta $fffb
                lda #$81
                sta $dd0d
                pla
                rts

        ;Frame start: pending start / stop / rate, then the SID 1 registers

dg_copy:        lda dg_pend
                beq dg_copyregs
                jsr dg_dopend
dg_copyregs:    ldx #$11
dg_copy1:       lda ghostregs,x
                sta $d400,x
                dex
                bpl dg_copy1
                lda ghostregs+$15
                sta $d415
                lda ghostregs+$16
                sta $d416
                lda dg_active
                bne dg_copyactive
dg_copyv3:      lda #$00                        ;no sample: voice 3 is the music's
                sta dg_boostf
                lda ghostregs+$14
                sta $d414
                lda ghostregs+$13
                sta $d413
                lda ghostregs+$12
                sta $d412
                lda ghostregs+$17
                sta $d417
                lda ghostregs+$18
                sta $d418
                rts
dg_copyactive:  lda dg_boostf                    ;auto boost: voice 3 gets a note ->
                beq dg_copyact2                 ;give the voice back, the rest of
                lda dg_bmode                    ;the sample plays classic
                cmp #$02
                bne dg_copyact2
                lda ghostregs+$12
                and #$01
                beq dg_copyact2
                lda #$00
                sta dg_boostf
                jsr dg_mode
                lda #$08
                sta dg_v3drop
dg_copyact2:    jsr dg_setor
                lda dg_boostf
                beq dg_copycl
                lda ghostregs+$17
                and #$fb
                sta $d417
                jmp dg_mutes
dg_copycl:      lda ghostregs+$14
                sta $d414
                lda ghostregs+$13
                sta $d413
                lda ghostregs+$12
                ldx dg_v3drop                   ;voice 3 back from boost: gate off
                beq dg_copycl2                  ;for one frame (test bit), the
                lda #$08                        ;note starts with its attack in
                ldx #$00                        ;the next frame
                stx dg_v3drop
dg_copycl2:     sta $d412
                lda ghostregs+$17
                sta $d417
dg_mutes:       lda dg_mute
                beq dg_mutex
                and #$20
                beq dg_mute2
                lda ghostregs+$04
                and #$01
                ora #$08
                sta $d404
dg_mute2:       lda dg_mute
                and #$40
                beq dg_mute3
                lda ghostregs+$0b
                and #$01
                ora #$08
                sta $d40b
dg_mute3:       lda dg_boostf
                bne dg_mutex
                lda dg_mute
                and #$80
                beq dg_mutex
                lda ghostregs+$12
                and #$01
                ora #$08
                sta $d412
dg_mutex:       rts

dg_dopend:      ldy dg_pend
                lda #$00
                sta dg_pend
                tya
                lsr
                bcs dg_start
                lsr
                bcs dg_stop
                lsr
                bcc dg_pendx
                lda dg_newper+1                 ;New period while the timer runs:
                cmp dg_curhi                    ;write the byte first that keeps
                sta dg_curhi                    ;the latch in between >= the
                bcc dg_perlofirst               ;smaller of old and new period
                sta $dd05                       ;(else a too short period floods
                lda dg_newper                   ;the C64 with NMIs)
                sta $dd04
                rts
dg_perlofirst:  lda dg_newper
                sta $dd04
                lda dg_newper+1
                sta $dd05
dg_pendx:       rts

dg_stop:        lda #$00
                sta $dd0e
                sta dg_active
                rts

dg_start:       lda #$00
                sta $dd0e
                ldx dg_newsmp
                lda dg_slo,x
                sta dg_src1+1
                sta dg_src2+1
                lda dg_shi,x
                sta dg_src1+2
                sta dg_src2+2
                lda dg_elo,x
                sta dg_endlo+1
                lda dg_ehi,x
                sta dg_endhi+1
                lda dg_llo,x
                sta dg_looplo+1
                lda dg_lhi,x
                sta dg_loophi+1
                lda dg_newmute
                sta dg_mute
                lda dg_newboost                 ;boost this sample? (dg_frame)
                bne dg_startb3
                lda dg_boostf                   ;voice 3 was boosted: give it back
                beq dg_startb3                  ;with a gate off frame
                lda #$08
                sta dg_v3drop
                lda #$00
dg_startb3:     sta dg_boostf
                ldy #(dg_nmiok-dg_br-2)         ;End in the start page: check the low byte
                lda dg_shi,x
                cmp dg_ehi,x
                bne dg_start2
                ldy #(dg_lochk-dg_br-2)
dg_start2:      sty dg_br+1
                lda #$00
                sta dg_ph+1
                lda dg_newper
                sta $dd04
                lda dg_newper+1
                sta $dd05
                sta dg_curhi
                lda #$01
                sta dg_active
                lda #$11                        ;start the timer first (exact
                sta $dd0e                       ;timing); the first NMI comes after
                jsr dg_mode                     ;111 cycles or more, mode and OR
                jsr dg_setor                    ;value are ready by then
                lda dg_boostf
                beq dg_start3
                lda #$00
                sta $d413
                lda #$f0
                sta $d414
                lda dg_wave
                sta $d412
dg_start3:      rts

        ;Mode of the current sample: OR mask and full / clean range (patches
        ;the NMI: full = NOP / AND #$0F / +0, clean = LSR / AND #$07 / +8)

dg_mode:        ldx #$f0
                lda dg_boostf
                beq dg_mode1
                ldx #$70
dg_mode1:       stx dg_ormv
              .IF (DG_DEPTH == 0)
                lda dg_boostf
              .ENDIF
              .IF (DG_DEPTH == 1)
                lda #$00
              .ENDIF
              .IF (DG_DEPTH == 2)
                lda #$01
              .ENDIF
                cmp dg_curfull                  ;NMI already patched for it?
                beq dg_modex
                sta dg_curfull
                cmp #$00
                beq dg_modecl
                lda #$ea
                ldx #$0f
                ldy #$00
                jmp dg_mode2
dg_modecl:      lda #$4a
                ldx #$07
                ldy #$08
dg_mode2:       sta dg_lsr1
                sta dg_lsr2
                stx dg_and1+1
                sty dg_orx
dg_modex:       rts

dg_setor:       lda ghostregs+$18
                sta dg_rest+1
                and dg_ormv
                ora dg_orx
                sta dg_or1+1
                sta dg_lsr2+6
                rts

        ;Frame end: look at the ghost voice

dg_frame:       lda ghostregs+$24
                sta dg_curctrl
                and #$08
                beq dg_notest
                lda dg_prevctrl
                and #$08
                bne dg_gateon
                lda ghostregs+$25               ;New note: AD = sample + mute bits
                and #$1f
                beq dg_trigstop
                cmp #DG_NUMSMP
                bcs dg_trigstop
                tay
                lda dg_shi,y
                beq dg_trigstop
                sty dg_newsmp
                lda ghostregs+$25
                and #$e0
                sta dg_newmute
                ldx #$00                        ;boost the new sample? auto: only
                lda dg_bmode                    ;while voice 3 is free
                beq dg_newb2
                cmp #$01
                beq dg_newb1
                lda ghostregs+$12
                and #$01
                bne dg_newb2
dg_newb1:       inx
dg_newb2:       stx dg_newboost
                jsr dg_calcper
                lda #$01
                sta dg_pend
                sta dg_running
                jmp dg_framex
dg_trigstop:    lda dg_running
                beq dg_framex
dg_dostop:      lda #$02
                sta dg_pend
                lda #$00
                sta dg_running
                beq dg_framex
dg_notest:      lda dg_curctrl
                and #$01
                bne dg_gateon
                lda dg_running
                bne dg_dostop
                beq dg_framex
dg_gateon:      lda dg_running
                beq dg_framex
                lda ghostregs+$20
                ora ghostregs+$21
                beq dg_framex
                lda ghostregs+$20
                cmp dg_lastf
                bne dg_fchg
                lda ghostregs+$21
                cmp dg_lastf+1
                beq dg_framex
dg_fchg:        ldy dg_newsmp
                jsr dg_calcper
                lda dg_pend
                ora #$04
                sta dg_pend
dg_framex:      lda dg_curctrl
                sta dg_prevctrl
                rts

        ;NMI period = K / frequency (24 / 16 bit division), Y = sample

dg_calcper:     lda ghostregs+$20
                sta dg_lastf
                lda ghostregs+$21
                sta dg_lastf+1
                ora dg_lastf
                bne dg_calcdiv
                lda dg_n0,y                     ;Frequency 0: the base rate
                sta dg_newper
                lda dg_n1,y
                sta dg_newper+1
                rts
dg_calcdiv:
                lda dg_k0,y
                sta dg_q
                lda dg_k1,y
                sta dg_q+1
                lda dg_k2,y
                sta dg_q+2
                lda #$00
                sta dg_r
                sta dg_r+1
                ldx #24
dg_divloop:     asl dg_q
                rol dg_q+1
                rol dg_q+2
                rol dg_r
                rol dg_r+1
                bcs dg_divforce
                lda dg_r
                sec
                sbc dg_lastf
                tay
                lda dg_r+1
                sbc dg_lastf+1
                bcc dg_divnext
                sta dg_r+1
                sty dg_r
                inc dg_q
                bne dg_divnext
dg_divforce:    lda dg_r
                sec
                sbc dg_lastf
                sta dg_r
                lda dg_r+1
                sbc dg_lastf+1
                sta dg_r+1
                inc dg_q
dg_divnext:     dex
                bne dg_divloop
                lda dg_q+2
                beq dg_divnoclip
                lda #$ff
                sta dg_q
                sta dg_q+1
dg_divnoclip:   lda dg_q+1
                bne dg_divok
                lda dg_q
                cmp #DG_MINPERIOD
                bcs dg_divok
                lda #DG_MINPERIOD
                sta dg_q
dg_divok:       lda dg_q                        ;CIA latch = period - 1
                sec
                sbc #$01
                sta dg_newper
                lda dg_q+1
                sbc #$00
                sta dg_newper+1
                rts

        ;The NMI: low nibble, then high nibble + next byte + end check

dg_nmi:         pha
dg_ph:          lda #$00
                eor #$01
                sta dg_ph+1
                beq dg_nmihi
dg_src1:        lda $ffff
dg_lsr1:        .BYTE ($ea)                     ;NOP, LSR ($4a) in the clean range
dg_and1:        and #$0f
dg_or1:         ora #$00
                sta $d418
                lda $dd0d
                pla
                .BYTE ($40)                     ;RTI (not known by the assembler)
dg_nmihi:
dg_src2:        lda $ffff
dg_lsr2:        .BYTE ($ea)                     ;NOP, LSR ($4a) in the clean range
                lsr                             ;(no label after a LSR: the
                lsr                             ;assembler would take it as the
                lsr                             ;operand)
                lsr
                ora #$00                        ;dg_lsr2+5 (operand dg_lsr2+6)
                sta $d418
                inc dg_src1+1
                inc dg_src2+1
dg_br:          bne dg_nmiok                    ;-> dg_lochk in the last page
                inc dg_src1+2
                inc dg_src2+2
                lda dg_src2+2
dg_endhi:       cmp #$00
                bne dg_nmiok
                lda dg_endlo+1                  ;Entered the last page
                beq dg_nmiatend
                lda #(dg_lochk-dg_br-2)
                sta dg_br+1
                bne dg_nmiok
dg_lochk:       lda dg_src2+1
dg_endlo:       cmp #$00
                bne dg_nmiok
dg_nmiatend:
dg_loophi:      lda #$00
                beq dg_nmiend
                sta dg_src1+2
                sta dg_src2+2
                cmp dg_endhi+1
                beq dg_looplo
                lda #(dg_nmiok-dg_br-2)
                sta dg_br+1
dg_looplo:      lda #$00
                sta dg_src1+1
                sta dg_src2+1
                jmp dg_nmiok
dg_nmiend:      sta $dd0e
                sta dg_active
dg_rest:        lda #$00
                sta $d418
dg_nmiok:       lda $dd0d
                pla
                .BYTE ($40)                     ;RTI (not known by the assembler)

dg_active:      .BYTE (0)
dg_pend:        .BYTE (0)
dg_prevctrl:    .BYTE (0)
dg_curctrl:     .BYTE (0)
dg_running:     .BYTE (0)
dg_newsmp:      .BYTE (0)
dg_newmute:     .BYTE (0)
dg_curhi:       .BYTE (0)
dg_detected:    .BYTE (0)
dg_is8580:      .BYTE (0)
dg_boostf:      .BYTE (0)                       ;the current sample is boosted
dg_bmode:       .BYTE (0)                       ;0 classic, 1 boost, 2 boost while voice 3 is free
dg_newboost:    .BYTE (0)
dg_curfull:     .BYTE (1)                       ;the NMI code is assembled for full
dg_v3drop:      .BYTE (0)
dg_orx:         .BYTE (0)
dg_wave:        .BYTE ($49)
dg_ormv:        .BYTE ($f0)
dg_mute:        .BYTE (0)
dg_newper:      .BYTE (0,0)
dg_lastf:       .BYTE (0,0)
dg_q:           .BYTE (0,0,0)
dg_r:           .BYTE (0,0)

        ;Sample tables & data will be inserted by the exporter
