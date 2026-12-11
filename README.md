# C64 DigiGoat

A music editor for the Commodore 64: **3 SID voices + a digi track for samples**, in the look of
the Amiga trackers. By **IT-Dummkopfen** (made with AI help). Version 1.4.1.

<img src="res/logo1024.png" width="160" alt="C64 DigiGoat logo">

![C64 DigiGoat with the demo song "Digi Funk Machine"](docs/screenshot.png)

In the eighties Chris Huelsbeck (Bad Cat), Martin Galway and others played drums, voices and
orchestra hits on the C64 next to the normal SID music: an NMI writes 4 bit samples into the
volume register $D418 thousands of times per second. C64 DigiGoat makes this easy - with a
fourth track for samples, a sample editor, a sample library and a player for your own C64
programs.

## Features

- **4 tracks**: SID 1, SID 2, SID 3 and DIGI, side by side like in ProTracker, with VU bars,
  a quadrascope and a sample panel; 24 colour schemes (Amiga is the default)
- **Digi track**: 4 bit samples via the CIA 2 timer NMI on $D418, 4000-9000 Hz, 2 samples per
  byte; the note sets the rate (play samples as melodies), key off stops, portamento and
  vibrato bend the rate; samples can loop
- **Clean samples**: a digi instrument can mute SID voices 1-3 exactly while its sample plays
  (like Bad Cat and Hülsbeck did), so the $D418 writes do not chop bass and lead; lean NMI
  (about 65 cycles per sample incl. interrupt overhead)
- **The old SID (6581)**: samples via $D418, like the 80s games (Bad Cat, Great Giana
  Sisters). Version 1.3 is made for the 6581 only; a runnable PRG shows an Amiga style
  "Guru Meditation" on an 8580 first and continues with any key.
  Digi range Full (normal 4 bit) or Clean (SID voices stay louder, explained in the manual)
- **Samples**: WAV import (8-32 bit, any rate), a sample editor (rate, base note, volume, loop,
  normalize, reverse, fade out, trim, resample) and a built-in library of 20 synthesised
  samples (drums, orchestra hit, brass, slap bass, funk guitar, voices, scratch ...);
  drag & drop a WAV onto a sample slot in the main window and it is converted at once
- **From C64 GrooveGoat**: random instruments, the instrument library (5000+ instruments),
  Improve, Bass / Chords / Arps, Beat (959 beats - on the digi track with digi drums),
  Compose (33 genres - with digi drums for the whole song), the orderlist editor, the
  instrument editor with ADSR graph, song info, output volume
- **Export**: C64 DigiGoat songs (.dgg), runnable PRG with a player screen, RSID files,
  music-only PRG / BIN, WAV (also single tracks), MP3, MP4 video with 4 oscilloscopes
- **Help**: a complete manual in English and German (L switches), keyboard reference, info page
- Windows 11, macOS (Apple Silicon and Intel), Linux

## Download

The GitHub Actions of this repository build these packages on every push (Actions tab,
artifacts) and attach them to a release for every `v*` tag:

- `C64DigiGoat-windows-x64.zip` - Windows 10/11
- `C64DigiGoat-macos-apple-silicon.zip` - Macs with M1 or newer (macOS 11+)
- `C64DigiGoat-macos-intel.zip` - Intel Macs (macOS 10.13+)
- `C64DigiGoat-linux-x86_64.AppImage` - Linux, runs on most distributions (make it executable)
- `C64DigiGoat-linux-x86_64.tar.gz` - Linux, the same program as a plain folder

The macOS apps are not notarized: open them the first time with right click > Open.

## Demo songs

`examples/the_giana_dance.dgg` - "Giana Sisters Dance Mix": the Great Giana Sisters title
music by Chris Hülsbeck as a dance track, with his original melodies, sounds and digi samples
(kick, hihat, snare) and the Bad Cat crash. It is also in `examples/` as SID and PRG (the PRG is
for the old SID 6581).

## Chris Hülsbeck samples

`samples/Chris_Huelsbeck/` holds 25 original samples from the C64 music of
[Chris Hülsbeck](https://de.wikipedia.org/wiki/Chris_H%C3%BClsbeck) - Bad Cat, Great Giana
Sisters, To be on Top, Down at the Trolls and Quadrophenia - one folder per song, as 8 bit WAV
files at their original C64 rates, with an `INDEX.txt`. They are also in the sample library of
the program (folder "Chris Huelsbeck"). A very warm thank you to Chris Hülsbeck for letting me
include his samples! The samples are his work and are included with his kind permission.

## Instrument library

`lib/instruments/` holds the instrument library of C64 GrooveGoat: 5325 instruments for the 6581
and the 8580, sorted by category (drums, bass, leads, pads, arpeggios, Viking and Electro
styles ...). The packages carry it next to the program (macOS: inside the app); the Library
button of the instrument panel, Beat and Compose use it.

## Changes

**1.4.1**
- Orderlist: the position shown in the pattern editor is highlighted (colour of the edit row),
  in the classic and in the vertical view
- Orderlist: scrolls fully left / right (horizontal wheel, trackpad, SHIFT+wheel) and up /
  down (the tracks with 2 SIDs; the positions in the vertical view)
- Example song: the_giana_dance (dgg, sid, prg)
- Manual: drag & drop of WAV files into the sample slots described in its own section

**1.4**
- Choosing the project folder: OK takes the folder shown, Cancel keeps the old folder (both
  were wrong before)
- File selector: asks before overwriting a file, OK always saves with the typed name, the
  name field starts with the cursor at the end, Cancel takes nothing over
- CTRL+S saves the song directly into its file
- Recent songs: the last 8 songs in the load dialog (Recent) and in the start window
- Orderlist: second view like the orderlist editor (positions as rows, with transpose, repeats
  and loop mark), button left of Edit or CTRL+SHIFT+O
- Sample library: folder "My Samples" with your own WAV files (Documents/C64 DigiGoat/My Samples)
- Drag a WAV file onto a sample slot: it is converted down to a fitting C64 rate
- Example song: giana_remix (dgg, sid, prg) instead of the two old demo songs

**1.3.1**
- Sample library: new folder "Chris Huelsbeck" with 25 original samples from Bad Cat, Great
  Giana Sisters, To be on Top, Down at the Trolls and Quadrophenia, one sub folder per song
  (also as WAV files in `samples/Chris_Huelsbeck`). The library now has folders and scrolls
- A very warm thank you to [Chris Hülsbeck](https://de.wikipedia.org/wiki/Chris_H%C3%BClsbeck)
  for letting me include his samples! (Info page, with a link to his Wikipedia page)

**1.3**
- Made for the old SID (6581) only: the 8580 / DigiBoost setting is gone, the editor, the SID
  and PRG export and the audio/video export always use the 6581. Songs saved with the 8580
  load as 6581 songs
- Runnable PRG: on an 8580 a "Guru Meditation" (black screen, red text, blinking red frame)
  says that the new SID was detected but the PRG is made for the old SID; any key starts the
  player with its normal colours
- PRG export: when the player screen needs more room than below $1000, the music is moved up
  automatically

**1.2**
- Simpler SID choice: "SID 6581 normal" or "SID 8580 + DigiBoost". The digi mode button
  (Auto / Classic / Boost) is gone; the exports always play normal on a 6581 and with
  DigiBoost on an 8580 (voice 3 only while it is free)
- Digi range: Full (normal 4 bit samples, the default for new songs) or Clean; no Auto any
  more. Clean is explained in detail in the manual. Songs made with Auto load as Clean and keep
  their sound

**1.1**
- Digi mode Auto no longer takes voice 3 away from the music: on the 8580 a sample is boosted
  only when it starts while voice 3 is free; when voice 3 gets a note during a boosted sample,
  the voice is given back at once (one frame gate off, the note starts with its attack) and the
  rest of the sample plays classic. Songs with a melody on voice 3 (Great Giana Sisters) now
  sound complete on the 8580. Boost (fixed) keeps the old behaviour
- One export for both SID models: SID and PRG files store the samples with the full 4 bit
  range, the player makes the clean range ((n >> 1) + 8) at run time for every sample that
  needs it. Before, the range was fixed at export time by the model set in the editor, so a
  6581 export played its samples with half the swing on an 8580 (and the editor preview did not
  match the C64)
- 6502 digi player: the CIA timer starts right after the sample is set up, the editor and the
  exported player now match 100 % in the test (`tests/digi_test.sh`)

**1.0.1**
- Digi range Auto (default): Full (volume 0-15) with the 8580 boost, so the 8580 samples are
  about twice as loud as before; Clean (8-15) on the 6581, so the SID voices stay loud and
  clear. Clean and Full can be chosen by hand
- Audio/video export no longer hangs (32 bit overflow with the live oscilloscope)
- Sample editor: mark with the mouse, Crop, Cut, Loop marked, Shorten to 50-300 ms (with a
  short fade), Undo
- Samples on the DIGI track play again: loading a sample makes its digi instrument, notes on the
  DIGI track always use a digi instrument, ordinary instruments there are shown red, and songs of
  1.0 with such notes are repaired when they are loaded
- 6502 player: a new sample rate while a sample plays could flood the C64 with NMIs (the timer
  latch was written in the wrong order) - fixed
- SID/PRG export: the packing results show "1 SID + digi track" and the exported samples, and
  warn about samples without a digi instrument
- Exports detect the SID model on the C64 (Auto: 6581 classic, 8580 boost), louder 8580 boost
- The instrument library is part of all packages
- Linux AppImage, separate macOS packages for Apple Silicon and Intel

## Building

    make TARGET=linux SDLINC=/usr/include/SDL2      # Linux (libsdl2-dev)
    make TARGET=msys2                               # Windows in MSYS2 MINGW64 (SDL2 static)
    make TARGET=macnative ARCH=arm64 SDLFW=dir      # macOS, dir contains SDL2.framework
    make TARGET=macnative ARCH=x86_64 SDLFW=dir     # macOS Intel

`src/gres.c` (fonts, logo, playroutines, manuals, sample library) is generated by
`tools/mkres.py`, the sample library by `tools/mksamples.py` (numpy, scipy).

## How the digi track works

- The digi track is channel 4 of the song. Internally it is voice 1 of a second "ghost" SID,
  so the GoatTracker sequencer (orderlists, patterns, transpose, tempo) works for it as usual.
- A digi instrument has the sample number in its Attack/Decay value, 1st frame wave $09 and
  no hard restart. The digi player (`src/dplayer.s`) watches the ghost voice once per frame:
  test bit = new note (start the sample), gate off = stop, frequency = NMI period (K / freq).
- The SID 1 registers come from the register buffer of the multi-SID GoatTracker player and are
  written at the start of every frame together with the digi decisions, so samples start in
  sync with the SID notes. The editor emulates the same in reSID (`src/gdigi.c`).
- `tests/digi_test.sh` runs the exported RSID on a 6502 emulation with CIA timers and NMI
  (`tools/digitrace.py`) and compares every $D418 write with the editor: 99.99 % match.

## Using the music in your own programs

Call the player address with the subtune in A (init) and player + 3 once per frame. The digi
player sets the NMI vectors $0318/$0319 and $FFFA/$FFFB and uses CIA 2 timer A; leave the NMI
and CIA 2 timer A to it.

## License

GNU General Public License v2 or later (see `LICENSE`). The C64 playroutines (`player.s`,
`altplayer.s`, `mplayer.s`, `dplayer.s`) and the PRG player frontend (`frontend.s`) do not fall
under the GPL: the music created with C64 DigiGoat can be used freely. The built-in samples
were synthesised for C64 DigiGoat and are free to use.

Based on C64 GrooveGoat by IT-Dummkopfen, [GoatTracker 2](https://sourceforge.net/projects/goattracker2/)
by Lasse Öörni (Cadaver) and the [GoatTracker 2 "Silver Fork"](https://github.com/joelricci/goattracker2)
by Joel Ricci. reSID by Dag Lem, reSID-fp by Antti S. Lankila. See `docs/credits.txt`.
