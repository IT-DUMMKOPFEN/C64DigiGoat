//
// C64 DigiGoat - the digital sample track (4th track)
//
// The digi track is channel 3 of the song (internally voice 1 of a second,
// "ghost" SID that never reaches the speakers). Its notes run through the
// normal GoatTracker sequencer; the digi player watches that ghost voice:
//
//   - test bit set (1st frame wave $09) -> start the sample number = AD value
//   - gate bit cleared (keyoff)          -> stop the sample
//   - frequency                          -> NMI rate = K / frequency
//
// On the C64 the samples are played with a CIA 2 timer NMI that writes 4 bit
// values into the volume register $D418 (like Bad Cat, Chris Huelsbeck 1987).
// The 8580 has almost no DC offset, so there "boost" mode holds voice 3 at a
// constant level (pulse + test bit, sustain F) while a sample plays.
//

#ifndef GDIGI_H
#define GDIGI_H

#include <stdio.h>
#include "gcommon.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DIGI_CHN 3                // song channel of the digi track
#define MAX_DIGI 32               // sample slots 1-31 (0 = none)
#define DIGI_SMPMASK 0x1f         // instrument AD: bits 0-4 sample, 5-7 muted SID voices
#define DIGI_NAMELEN 24
#define DIGI_MAXLEN 65000         // samples (4 bit nibbles) per slot
#define DIGI_MINPERIOD 110        // NMI period limit in cycles (~9 kHz PAL)
#define DIGI_DEFRATE 7000
#define DIGI_DEFNOTE 48           // C-4

#define DIGIMODE_AUTO 0           // 6581: classic, 8580: boost
#define DIGIMODE_CLASSIC 1
#define DIGIMODE_BOOST 2
// digi range: the volume nibbles a sample uses. Clean: 8-15, the SID voices
// keep at least half their volume and are chopped much less; Full: 0-15, the
// loudest samples, the voices are modulated completely. Auto (default): Full
// when the 8580 boost is on (one SID voice is all the level the 8580 has),
// else Clean.
#define DIGIDEPTH_AUTO 0
#define DIGIDEPTH_CLEAN 1
#define DIGIDEPTH_FULL 2

typedef struct
{
  char name[DIGI_NAMELEN];
  signed char *data;              // 8 bit signed PCM at "rate" Hz
  int length;                     // in samples
  int rate;                       // playback rate at the base note (Hz)
  int basenote;                   // 0-95 (GoatTracker note index, 48 = C-4)
  int volume;                     // 0-200 % gain for the 4 bit conversion
  int loop;                       // 1: loop from loopstart to the end
  int loopstart;                  // sample index (rounded to an even value)
} DIGISAMPLE;

#ifndef GDIGI_C
extern DIGISAMPLE digisample[MAX_DIGI];
extern unsigned char digiinstr[MAX_INSTR];
extern int digidepth;
extern int digimode;
extern short *digiscope;          // nibble (0-15, -1 = off) per output sample of the last fill
#endif


// sample bank
void digi_clearall(void);
void digi_clearsample(int s);
int digi_setsample(int s, const char *name, const signed char *data, int len, int rate);
int digi_firstfree(void);
int digi_count(void);
int digi_nibbles(int s, unsigned char *out);   // 4 bit values (full range), returns the count (even)
unsigned char digi_clean(unsigned char nibble); // full -> clean range: (n >> 1) + 8
int digi_bytes(int s);                         // C64 memory of a sample (2 nibbles per byte)
int digi_totalbytes(void);
unsigned digi_kvalue(int s, int ntsc);         // NMI period = K / frequency
int digi_period(int s, unsigned freq, int ntsc);
int digi_nativeperiod(int s, int ntsc);
void digi_dirty(int s);
int digi_boost(void);                          // effective mode for the current SID model

// sample files
int digi_loadwav(const char *name, int s, int rate);
int digi_savewav(const char *name, int s);
int digi_loadraw(const unsigned char *wav, int len, int s, int rate, const char *name);

// built-in library and sample tools
int digi_libcount(void);
const char *digi_libname(int i);
const char *digi_libfolder(int i);
int digi_wavinfo(const char *name, int *srate, double *seconds);
int digi_autorate(const char *name);
int digi_liblength(int i);
int digi_librate(int i);
int digi_libload(int i, int s);
int digi_libfind(const char *name);
void digi_normalize(int s);
void digi_reverse(int s);
int digi_resample(int s, int newrate);
void digi_trim(int s);
void digi_fadeout(int s);

// digi instruments: AD = sample number, no hard restart, 1st frame $09
int digi_makeinstrument(int ins, int s);
int digi_isinstrument(int ins);
int digi_instrsample(int ins);
int digi_instrmute(int ins);
void digi_setdepth(int depth);
int digi_fullrange(void);
void digi_crop(int s, int a, int b);
void digi_cutrange(int s, int a, int b);
void digi_setlength(int s, int n);
void digi_setinstrmute(int ins, int mask);
int digi_sampleused(int s);

// dialogs and actions (gdigidlg.c)
void sample_play(int s, int note);
void sample_stop(void);
int sample_digiinstrument(int s, int create);
void sample_makeinstrument(void);
void sample_loadwav(void);
void sample_dropwav(const char *file, int mx, int my);
void samplelibrary(void);
void sampleeditor(void);

void *digi_save(void);
void digi_restore(const void *p);
void digi_freesnap(void *p);

// song file block
void digi_write(FILE *f);
int digi_read(const unsigned char *buf, int len);

// emulation (editor, WAV/MP4 export): called at the end of every playroutine frame
void digi_frame(void);
void digi_reset(void);
void digi_preview(int s, int note);
void digi_stoppreview(void);
// mixer side (gsid.cpp, SID 0 only)
void digi_applypending(void);
int digi_active(void);
int digi_boosted(void);                        // a sample plays and holds voice 3 (boost)
int digi_cyclestonmi(void);
int digi_advance(int cycles);                  // 1 if an NMI wrote $D418
unsigned char digi_override(int reg, unsigned char value);
int digi_currentnibble(void);
int digi_playingsample(void);
int digi_position(void);
void digi_setclock(int clock);

#ifdef __cplusplus
}
#endif

#endif
