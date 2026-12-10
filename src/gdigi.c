//
// C64 DigiGoat - the digital sample track (see gdigi.h)
//

#define GDIGI_C

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "goattrk2.h"
#include "gdigi.h"

DIGISAMPLE digisample[MAX_DIGI];
unsigned char digiinstr[MAX_INSTR];
int digimode = DIGIMODE_AUTO;
int digidepth = DIGIDEPTH_AUTO;
short *digiscope = NULL;

// 4 bit cache of every sample
static unsigned char *nibcache[MAX_DIGI];
static int nibcount[MAX_DIGI];
static int nibdirty[MAX_DIGI];

static int clock_hz = 985248;

// ---------------------------------------------------------------------------
// Sample bank
// ---------------------------------------------------------------------------

void digi_dirty(int s)
{
  if ((s > 0) && (s < MAX_DIGI)) nibdirty[s] = 1;
}

void digi_clearsample(int s)
{
  if ((s <= 0) || (s >= MAX_DIGI)) return;
  free(digisample[s].data);
  memset(&digisample[s], 0, sizeof(DIGISAMPLE));
  digisample[s].rate = DIGI_DEFRATE;
  digisample[s].basenote = DIGI_DEFNOTE;
  digisample[s].volume = 100;
  digi_dirty(s);
}

void digi_clearall(void)
{
  int s;
  for (s = 1; s < MAX_DIGI; s++) digi_clearsample(s);
  memset(digiinstr, 0, sizeof digiinstr);
  digimode = DIGIMODE_AUTO;
  digidepth = DIGIDEPTH_FULL;     // new songs: normal (full) range
  digi_reset();
}

void digi_setdepth(int depth)
{
  int s;
  // since 1.2 only Full and Clean (Clean = the old Auto: boosted samples stay full)
  digidepth = (depth == DIGIDEPTH_FULL) ? DIGIDEPTH_FULL : DIGIDEPTH_CLEAN;
  for (s = 1; s < MAX_DIGI; s++) digi_dirty(s);
}

int digi_fullrange(void)
{
  return digidepth == DIGIDEPTH_FULL;
}

int digi_setsample(int s, const char *name, const signed char *data, int len, int rate)
{
  if ((s <= 0) || (s >= MAX_DIGI)) return 0;
  if (len > DIGI_MAXLEN) len = DIGI_MAXLEN;
  if (len < 0) len = 0;
  free(digisample[s].data);
  digisample[s].data = NULL;
  if (len)
  {
    digisample[s].data = (signed char *)malloc(len);
    if (!digisample[s].data) return 0;
    memcpy(digisample[s].data, data, len);
  }
  digisample[s].length = len;
  if (rate < 1000) rate = 1000;
  if (rate > 20000) rate = 20000;
  digisample[s].rate = rate;
  if (!digisample[s].basenote) digisample[s].basenote = DIGI_DEFNOTE;
  if (!digisample[s].volume) digisample[s].volume = 100;
  if (digisample[s].loopstart >= len) { digisample[s].loopstart = 0; digisample[s].loop = 0; }
  memset(digisample[s].name, 0, DIGI_NAMELEN);
  strncpy(digisample[s].name, name ? name : "", DIGI_NAMELEN - 1);
  digi_dirty(s);
  return 1;
}

int digi_firstfree(void)
{
  int s;
  for (s = 1; s < MAX_DIGI; s++)
    if (!digisample[s].length) return s;
  return 0;
}

int digi_count(void)
{
  int s, n = 0;
  for (s = 1; s < MAX_DIGI; s++)
    if (digisample[s].length) n++;
  return n;
}

// 4 bit conversion: signed 8 bit -> 0-15 around 8, with the volume gain.
// The length is rounded up to an even count (2 nibbles per C64 byte).
// Samples are always stored with the full range; the clean range (8-15, half
// the swing of the volume register) is made when a sample plays: (n >> 1) + 8,
// on the C64 by the digi player at run time, so that one export works on the
// 6581 and the 8580 (see digi_clean()).
int digi_nibbles(int s, unsigned char *out)
{
  DIGISAMPLE *d;
  int c, n;
  if ((s <= 0) || (s >= MAX_DIGI)) return 0;
  d = &digisample[s];
  n = (d->length + 1) & ~1;
  for (c = 0; c < n; c++)
  {
    int v = (c < d->length) ? d->data[c] : 0;
    int q = (int)floor(v * d->volume / 100.0 / 16.0 + 8.5);
    if (q < 0) q = 0;
    if (q > 15) q = 15;
    out[c] = q;
  }
  return n;
}

unsigned char digi_clean(unsigned char nibble)
{
  return (nibble >> 1) | 8;
}

static const unsigned char *getnibbles(int s, int *count)
{
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length))
  {
    *count = 0;
    return NULL;
  }
  if ((nibdirty[s]) || (!nibcache[s]))
  {
    free(nibcache[s]);
    nibcache[s] = (unsigned char *)malloc(digisample[s].length + 2);
    nibcount[s] = nibcache[s] ? digi_nibbles(s, nibcache[s]) : 0;
    nibdirty[s] = 0;
  }
  *count = nibcount[s];
  return nibcache[s];
}

int digi_bytes(int s)
{
  if ((s <= 0) || (s >= MAX_DIGI)) return 0;
  return (digisample[s].length + 1) / 2;
}

int digi_totalbytes(void)
{
  int s, n = 0;
  for (s = 1; s < MAX_DIGI; s++) n += digi_bytes(s);
  return n;
}

// K = clock * F(basenote) / rate, so that the NMI period for the
// frequency F of the played note is K / F
unsigned digi_kvalue(int s, int ntsc)
{
  double clk = ntsc ? 1022727.0 : 985248.0;
  int bn;
  unsigned f;
  double k;
  if ((s <= 0) || (s >= MAX_DIGI)) return 0;
  bn = digisample[s].basenote;
  if (bn < 0) bn = 0;
  if (bn > MAX_NOTES - 1) bn = MAX_NOTES - 1;
  f = freqtbllo[bn] | (freqtblhi[bn] << 8);
  k = clk * f / (double)digisample[s].rate;
  if (k > 16777215.0) k = 16777215.0;
  return (unsigned)(k + 0.5);
}

// the period at the base note (used while the frequency is still 0)
int digi_nativeperiod(int s, int ntsc)
{
  double clk = ntsc ? 1022727.0 : 985248.0;
  int p;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].rate)) return 65535;
  p = (int)(clk / digisample[s].rate + 0.5);
  if (p > 65535) p = 65535;
  if (p < DIGI_MINPERIOD) p = DIGI_MINPERIOD;
  return p;
}

// exactly like the 6502 division in dplayer.s
int digi_period(int s, unsigned freq, int ntsc)
{
  unsigned k = digi_kvalue(s, ntsc);
  unsigned p;
  if (!freq) return digi_nativeperiod(s, ntsc);
  p = k / freq;
  if (p > 65535) p = 65535;
  if (p < DIGI_MINPERIOD) p = DIGI_MINPERIOD;
  return (int)p;
}

int digi_boost(void)
{
  if (digimode == DIGIMODE_CLASSIC) return 0;
  if (digimode == DIGIMODE_BOOST) return 1;
  return editorInfo.sidmodel ? 1 : 0;
}

// ---------------------------------------------------------------------------
// Digi instruments
// ---------------------------------------------------------------------------

// a wavetable program "11 00 / FF 00": gate on after the 1st frame wave $09
static int digiwaveprog(void)
{
  int p;
  for (p = 0; p < MAX_TABLELEN - 1; p++)
  {
    if ((ltable[WTBL][p] == 0x11) && (rtable[WTBL][p] == 0x00) &&
        (ltable[WTBL][p+1] == 0xff) && (rtable[WTBL][p+1] == 0x00))
      return p + 1;
  }
  // append after the last used entry
  for (p = MAX_TABLELEN - 1; p >= 0; p--)
    if ((ltable[WTBL][p]) || (rtable[WTBL][p])) break;
  p++;
  if (p + 2 > MAX_TABLELEN) return 0;
  ltable[WTBL][p] = 0x11;
  rtable[WTBL][p] = 0x00;
  ltable[WTBL][p+1] = 0xff;
  rtable[WTBL][p+1] = 0x00;
  return p + 1;
}

int digi_makeinstrument(int ins, int s)
{
  int w;
  if ((ins <= 0) || (ins >= MAX_INSTR - 1) || (s <= 0) || (s >= MAX_DIGI)) return 0;
  w = digiwaveprog();
  if (!w) return 0;
  memset(&instr[ins], 0, sizeof(INSTR));
  instr[ins].ad = s;
  instr[ins].sr = 0x00;
  instr[ins].ptr[WTBL] = w;
  instr[ins].firstwave = 0x09;
  instr[ins].gatetimer = 0xc2;     // no hard restart, no gateoff
  snprintf(instr[ins].name, MAX_INSTRNAMELEN, "%s", digisample[s].name[0] ? digisample[s].name : "Digi");
  digiinstr[ins] = 1;
  return 1;
}

int digi_isinstrument(int ins)
{
  if ((ins <= 0) || (ins >= MAX_INSTR)) return 0;
  return digiinstr[ins] ? 1 : 0;
}

// is sample s played by a digi instrument (only those are exported)?
int digi_sampleused(int s)
{
  int i;
  for (i = 1; i < MAX_INSTR; i++)
    if ((digiinstr[i]) && ((instr[i].ad & DIGI_SMPMASK) == s)) return 1;
  return 0;
}

int digi_instrsample(int ins)
{
  if (!digi_isinstrument(ins)) return 0;
  return instr[ins].ad & DIGI_SMPMASK;
}

// SID voices (bits 0-2) muted while the sample of a digi instrument plays
int digi_instrmute(int ins)
{
  if (!digi_isinstrument(ins)) return 0;
  return instr[ins].ad >> 5;
}

void digi_setinstrmute(int ins, int mask)
{
  if (!digi_isinstrument(ins)) return;
  instr[ins].ad = (instr[ins].ad & DIGI_SMPMASK) | ((mask & 7) << 5);
}

// ---------------------------------------------------------------------------
// WAV files
// ---------------------------------------------------------------------------

static unsigned rd16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static unsigned rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }

int digi_loadraw(const unsigned char *wav, int len, int s, int rate, const char *name)
{
  int pos = 12;
  int fmt = 0, chans = 0, srate = 0, bits = 0;
  const unsigned char *pcm = NULL;
  int pcmlen = 0;
  int frames, c, ch, outlen;
  float *mono;
  signed char *out;
  float peak = 0;

  if ((len < 12) || (memcmp(wav, "RIFF", 4)) || (memcmp(wav + 8, "WAVE", 4))) return 0;
  while (pos + 8 <= len)
  {
    unsigned clen = rd32(wav + pos + 4);
    const unsigned char *cd = wav + pos + 8;
    if (clen > (unsigned)(len - pos - 8)) clen = len - pos - 8;
    if (!memcmp(wav + pos, "fmt ", 4) && (clen >= 16))
    {
      fmt = rd16(cd);
      chans = rd16(cd + 2);
      srate = rd32(cd + 4);
      bits = rd16(cd + 14);
      if ((fmt == 0xfffe) && (clen >= 26)) fmt = rd16(cd + 24);
    }
    if (!memcmp(wav + pos, "data", 4))
    {
      pcm = cd;
      pcmlen = clen;
    }
    pos += 8 + clen + (clen & 1);
  }
  if ((!pcm) || (chans < 1) || (srate < 1000)) return 0;
  if (!(((fmt == 1) && ((bits == 8) || (bits == 16) || (bits == 24) || (bits == 32))) || ((fmt == 3) && (bits == 32)))) return 0;

  frames = pcmlen / (chans * bits / 8);
  if (frames <= 0) return 0;
  mono = (float *)malloc(frames * sizeof(float));
  if (!mono) return 0;
  for (c = 0; c < frames; c++)
  {
    float sum = 0;
    for (ch = 0; ch < chans; ch++)
    {
      const unsigned char *p = pcm + (c * chans + ch) * (bits / 8);
      float v;
      if (fmt == 3)
      {
        unsigned u = rd32(p);
        memcpy(&v, &u, 4);
      }
      else if (bits == 8) v = (p[0] - 128) / 128.0f;
      else if (bits == 16) v = (short)rd16(p) / 32768.0f;
      else if (bits == 24) v = ((int)((p[0] << 8) | (p[1] << 16) | ((unsigned)p[2] << 24)) >> 8) / 8388608.0f;
      else v = (int)rd32(p) / 2147483648.0f;
      sum += v;
    }
    mono[c] = sum / chans;
  }

  if (rate <= 0) rate = srate < DIGI_DEFRATE ? srate : DIGI_DEFRATE;
  outlen = (int)((double)frames * rate / srate);
  if (outlen > DIGI_MAXLEN) outlen = DIGI_MAXLEN;
  if (outlen < 2) outlen = 2;
  {
    float *res = (float *)malloc(outlen * sizeof(float));
    double step = (double)srate / rate;
    if (!res) { free(mono); return 0; }
    for (c = 0; c < outlen; c++)
    {
      // box filter over the input span (anti-aliasing when downsampling)
      double a = c * step, b = a + (step > 1.0 ? step : 1.0);
      int i0 = (int)a, i1 = (int)b;
      float sum = 0;
      int n = 0, i;
      if (step <= 1.0)
      {
        double f = a - i0;
        float v0 = mono[i0 < frames ? i0 : frames - 1];
        float v1 = mono[i0 + 1 < frames ? i0 + 1 : frames - 1];
        res[c] = (float)(v0 + (v1 - v0) * f);
      }
      else
      {
        for (i = i0; (i < i1) && (i < frames); i++) { sum += mono[i]; n++; }
        res[c] = n ? sum / n : 0;
      }
      if (fabsf(res[c]) > peak) peak = fabsf(res[c]);
    }
    out = (signed char *)malloc(outlen);
    if (!out) { free(res); free(mono); return 0; }
    if (peak < 0.0001f) peak = 1.0f;
    for (c = 0; c < outlen; c++)
    {
      int v = (int)lrintf(res[c] / peak * 127.0f);
      if (v > 127) v = 127;
      if (v < -128) v = -128;
      out[c] = v;
    }
    free(res);
  }
  free(mono);
  c = digi_setsample(s, name, out, outlen, rate);
  free(out);
  return c;
}

// Rate and length of a WAV file from its header (no loading of the samples)
int digi_wavinfo(const char *name, int *srate, double *seconds)
{
  unsigned char h[4096];
  int n, pos = 12, chans = 0, bits = 0, rate = 0;
  long fsize;
  FILE *f = fopen(name, "rb");
  if (!f) return 0;
  n = fread(h, 1, sizeof h, f);
  fseek(f, 0, SEEK_END);
  fsize = ftell(f);
  fclose(f);
  if ((n < 12) || (memcmp(h, "RIFF", 4)) || (memcmp(h + 8, "WAVE", 4))) return 0;
  while (pos + 8 <= n)
  {
    unsigned clen = rd32(h + pos + 4);
    if (!memcmp(h + pos, "fmt ", 4) && (pos + 24 <= n))
    {
      chans = rd16(h + pos + 10);
      rate = rd32(h + pos + 12);
      bits = rd16(h + pos + 22);
    }
    if (!memcmp(h + pos, "data", 4))
    {
      long dlen = clen;
      if (dlen > fsize - pos - 8) dlen = fsize - pos - 8;
      if ((chans < 1) || (bits < 8) || (rate < 1000)) return 0;
      if (srate) *srate = rate;
      if (seconds) *seconds = (double)dlen / (chans * (bits / 8)) / rate;
      return 1;
    }
    pos += 8 + clen + (clen & 1);
  }
  return 0;
}

// The rate a WAV gets on the C64 when it is dropped or comes from "My Samples":
// rates up to 8500 Hz stay, higher rates are converted down - short sounds
// (drums, up to 0.6 s) to 7500 Hz, longer ones (bass, chords, voices) to 6000 Hz.
int digi_autorate(const char *name)
{
  int sr = 0;
  double sec = 0;
  if (!digi_wavinfo(name, &sr, &sec)) return 0;
  if (sr <= 8500) return sr;
  return (sec <= 0.6) ? 7500 : 6000;
}

int digi_loadwav(const char *name, int s, int rate)
{
  FILE *f = fopen(name, "rb");
  unsigned char *buf;
  long size;
  int ok;
  char base[DIGI_NAMELEN];
  const char *p, *b = name;
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
  if ((size <= 12) || (size > 64 * 1024 * 1024)) { fclose(f); return 0; }
  buf = (unsigned char *)malloc(size);
  if (!buf) { fclose(f); return 0; }
  if (fread(buf, size, 1, f) != 1) { free(buf); fclose(f); return 0; }
  fclose(f);
  for (p = name; *p; p++) if ((*p == '/') || (*p == '\\')) b = p + 1;
  snprintf(base, sizeof base, "%s", b);
  {
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
  }
  ok = digi_loadraw(buf, size, s, rate, base);
  free(buf);
  return ok;
}

static void wr16(FILE *f, unsigned v) { fputc(v & 0xff, f); fputc((v >> 8) & 0xff, f); }
static void wr32(FILE *f, unsigned v) { wr16(f, v & 0xffff); wr16(f, v >> 16); }

int digi_savewav(const char *name, int s)
{
  FILE *f;
  int c, n;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return 0;
  f = fopen(name, "wb");
  if (!f) return 0;
  n = digisample[s].length;
  fwrite("RIFF", 4, 1, f);
  wr32(f, 36 + n * 2);
  fwrite("WAVEfmt ", 8, 1, f);
  wr32(f, 16);
  wr16(f, 1);
  wr16(f, 1);
  wr32(f, digisample[s].rate);
  wr32(f, digisample[s].rate * 2);
  wr16(f, 2);
  wr16(f, 16);
  fwrite("data", 4, 1, f);
  wr32(f, n * 2);
  for (c = 0; c < n; c++) wr16(f, (unsigned)(digisample[s].data[c] * 256) & 0xffff);
  return fclose(f) == 0;
}

// ---------------------------------------------------------------------------
// Song file block
//   "DIGI" version mode count, per sample: slot name[24] len32 rate16
//   basenote volume loop loopstart32 data[len]; then 64 bytes digiinstr
// ---------------------------------------------------------------------------

void digi_write(FILE *f)
{
  int s;
  fwrite("DIGI", 4, 1, f);
  fputc(1, f);
  fputc(digimode | (digidepth == DIGIDEPTH_FULL ? 0x10 : 0) | (digidepth == DIGIDEPTH_CLEAN ? 0x20 : 0), f);
  fputc(digi_count(), f);
  for (s = 1; s < MAX_DIGI; s++)
  {
    DIGISAMPLE *d = &digisample[s];
    if (!d->length) continue;
    fputc(s, f);
    fwrite(d->name, DIGI_NAMELEN, 1, f);
    wr32(f, d->length);
    wr16(f, d->rate);
    fputc(d->basenote, f);
    fputc(d->volume, f);
    fputc(d->loop, f);
    wr32(f, d->loopstart);
    fwrite(d->data, d->length, 1, f);
  }
  fwrite(digiinstr, MAX_INSTR, 1, f);
}

int digi_read(const unsigned char *buf, int len)
{
  int pos = 0, n, i;
  digi_clearall();
  if ((len < 7) || (memcmp(buf, "DIGI", 4))) return 0;
  pos = 4;
  if (buf[pos++] != 1) return 0;
  digimode = buf[pos] & 0x0f;
  // songs before 1.2: Auto played clean on the 6581 -> Clean keeps their sound
  digidepth = (buf[pos] & 0x10) ? DIGIDEPTH_FULL : DIGIDEPTH_CLEAN;
  pos++;
  digimode = DIGIMODE_AUTO;       // since 1.2 always: 6581 normal, 8580 DigiBoost
  n = buf[pos++];
  for (i = 0; i < n; i++)
  {
    int s, l;
    char name[DIGI_NAMELEN];
    if (pos + 1 + DIGI_NAMELEN + 13 > len) return 0;
    s = buf[pos++];
    memcpy(name, buf + pos, DIGI_NAMELEN);
    name[DIGI_NAMELEN - 1] = 0;
    pos += DIGI_NAMELEN;
    l = rd32(buf + pos); pos += 4;
    if ((s <= 0) || (s >= MAX_DIGI) || (l < 0) || (l > DIGI_MAXLEN) || (pos + 9 + l > len)) return 0;
    {
      int rate = rd16(buf + pos);
      int bn = buf[pos + 2], vol = buf[pos + 3], loop = buf[pos + 4];
      int ls = rd32(buf + pos + 5);
      pos += 9;
      digi_setsample(s, name, (const signed char *)(buf + pos), l, rate);
      digisample[s].basenote = bn < MAX_NOTES ? bn : DIGI_DEFNOTE;
      digisample[s].volume = vol;
      digisample[s].loop = loop ? 1 : 0;
      digisample[s].loopstart = (ls < l) ? (ls & ~1) : 0;
      pos += l;
    }
  }
  if (pos + MAX_INSTR <= len)
  {
    memcpy(digiinstr, buf + pos, MAX_INSTR);
    pos += MAX_INSTR;
  }
  return pos;
}

// ---------------------------------------------------------------------------
// Emulation. digi_frame() mirrors dg_frame in dplayer.s (at the end of the
// frame), digi_applypending() mirrors dg_copy (at the start of the next
// frame, together with the SID register writes), digi_advance() the NMI.
// ---------------------------------------------------------------------------

#define PEND_START 1
#define PEND_STOP 2
#define PEND_PERIOD 4

static struct
{
  // frame side
  unsigned char prevctrl;
  unsigned lastfreq;
  int pend;
  int pendsample;
  int pendmute;
  int mute;
  int pendperiod;
  int preview;
  int running;          // started (as far as the frame side knows)
  int boosted;          // the current sample uses voice 3 as the level (boost)
  int clean;            // the current sample plays in the clean range
  int v3drop;           // voice 3 back from boost: gate off for this frame
  // NMI side
  volatile int active;
  int smp;
  const unsigned char *nib;
  int pos, end, loop, loopstart;
  int period, count;
  int value;            // last value written to $D418 by the NMI
} dg;

void digi_setclock(int clock)
{
  clock_hz = clock;
}

void digi_reset(void)
{
  memset(&dg, 0, sizeof dg);
}

void digi_preview(int s, int note)
{
  unsigned f;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  if (note < 0) note = digisample[s].basenote;
  if (note > MAX_NOTES - 1) note = MAX_NOTES - 1;
  f = freqtbllo[note] | (freqtblhi[note] << 8);
  dg.pendsample = s;
  dg.pendperiod = digi_period(s, f, editorInfo.ntsc);
  dg.pendmute = 0;
  dg.pend = PEND_START;
  dg.preview = 1;
  dg.running = 1;
}

void digi_stoppreview(void)
{
  if (dg.preview)
  {
    dg.pend = PEND_STOP;
    dg.preview = 0;
    dg.running = 0;
  }
}

void digi_frame(void)
{
  unsigned char *r = sidreg[1];
  unsigned char ctrl = r[4];
  unsigned freq = r[0] | (r[1] << 8);

  if (numchannels <= DIGI_CHN) return;
  if ((ctrl & 0x08) && (!(dg.prevctrl & 0x08)))
  {
    int s = r[5] & DIGI_SMPMASK;
    if ((s > 0) && (s < MAX_DIGI) && (digisample[s].length) && (digi_sampleused(s)) && (!chn[DIGI_CHN].mute))
    {
      dg.pendsample = s;
      dg.pendmute = r[5] >> 5;
      dg.pendperiod = digi_period(s, freq, editorInfo.ntsc);
      dg.pend = PEND_START;
      dg.lastfreq = freq;
      dg.running = 1;
      dg.preview = 0;
    }
    else if (dg.running && !dg.preview)
    {
      dg.pend = PEND_STOP;
      dg.running = 0;
    }
  }
  else if ((!(ctrl & 0x09)) && (dg.running) && (!dg.preview))
  {
    dg.pend = PEND_STOP;
    dg.running = 0;
  }
  else if ((dg.running) && (!dg.preview) && (freq != dg.lastfreq) && (freq))
  {
    dg.lastfreq = freq;
    dg.pendperiod = digi_period(dg.pendsample, freq, editorInfo.ntsc);
    dg.pend |= PEND_PERIOD;
  }
  dg.prevctrl = ctrl;
  if ((chn[DIGI_CHN].mute) && (dg.running) && (!dg.preview))
  {
    dg.pend = PEND_STOP;
    dg.running = 0;
  }
}

// boost for a sample that starts now (dg_start in dplayer.s)
static int boostnow(void)
{
  if (digimode == DIGIMODE_CLASSIC) return 0;
  if (digimode == DIGIMODE_BOOST) return 1;
  // auto: on the 8580, and only while voice 3 is free
  return editorInfo.sidmodel && !(sidreg[0][0x12] & 1);
}

static void dg_setsamplemode(void)
{
  // Clean only for samples played via $D418; boosted samples (8580) stay full
  dg.clean = (digidepth == DIGIDEPTH_CLEAN) && (!dg.boosted);
}

static void applypending2(void);

void digi_applypending(void)
{
  dg.v3drop = 0;
  applypending2();
  // dg_copy: auto boost gives voice 3 back when it gets a note; without a
  // sample voice 3 belongs to the music
  if (dg.active)
  {
    if ((dg.boosted) && (digimode == DIGIMODE_AUTO) && (sidreg[0][0x12] & 1))
    {
      dg.boosted = 0;
      dg_setsamplemode();
      dg.v3drop = 1;
    }
  }
  else dg.boosted = 0;
}

static void applypending2(void)
{
  int p = dg.pend;
  if (!p) return;
  dg.pend = 0;
  if (p & PEND_STOP)
  {
    dg.active = 0;
    return;
  }
  if (p & PEND_START)
  {
    int n, old = dg.boosted;
    dg.nib = getnibbles(dg.pendsample, &n);
    if (!dg.nib) { dg.active = 0; return; }
    dg.boosted = boostnow();
    if ((old) && (!dg.boosted)) dg.v3drop = 1;
    dg_setsamplemode();
    dg.smp = dg.pendsample;
    dg.mute = dg.pendmute;
    dg.pos = 0;
    dg.end = n;
    dg.loop = digisample[dg.smp].loop;
    dg.loopstart = digisample[dg.smp].loopstart & ~1;
    if (dg.loopstart >= n) dg.loop = 0;
    dg.period = dg.pendperiod;
    dg.count = dg.period;
    dg.value = sidreg[0][0x18];
    dg.active = 1;
    return;
  }
  if (p & PEND_PERIOD) dg.period = dg.pendperiod;
}

int digi_active(void)
{
  return dg.active;
}

int digi_boosted(void)
{
  return dg.active && dg.boosted;
}

int digi_cyclestonmi(void)
{
  return dg.active ? dg.count : 0x7fffffff;
}

static unsigned char orbits(void)
{
  return sidreg[0][0x18] & (dg.boosted ? 0x70 : 0xf0);
}

int digi_advance(int cycles)
{
  if (!dg.active) return 0;
  dg.count -= cycles;
  if (dg.count > 0) return 0;
  dg.count += dg.period;
  dg.value = (dg.clean ? digi_clean(dg.nib[dg.pos]) : dg.nib[dg.pos]) | orbits();
  dg.pos++;
  if (dg.pos >= dg.end)
  {
    if (dg.loop) dg.pos = dg.loopstart;
    else
    {
      dg.active = 0;
      dg.running = dg.running && dg.preview ? 0 : dg.running;
      dg.value = sidreg[0][0x18];
    }
  }
  return 1;
}

unsigned char digi_override(int reg, unsigned char value)
{
  if (!dg.active) return value;
  switch (reg)
  {
    case 0x18: return dg.value;
    // muted SID voices: test bit on, waveform off, gate unchanged
    case 0x04: if (dg.mute & 1) return (value & 0x01) | 0x08; break;
    case 0x0b: if (dg.mute & 2) return (value & 0x01) | 0x08; break;
    case 0x12:
    if ((dg.mute & 4) && (!dg.boosted)) return (value & 0x01) | 0x08;
    if ((dg.v3drop) && (!dg.boosted)) return 0x08;
    break;
  }
  if (dg.boosted)
  {
    switch (reg)
    {
      case 0x12: return editorInfo.sidmodel ? 0x19 : 0x49;   // 8580: level 0 adds to its offset
      case 0x13: return 0x00;
      case 0x14: return 0xf0;
      case 0x17: return value & 0xfb;
    }
  }
  return value;
}

int digi_currentnibble(void)
{
  if (!dg.active) return -1;
  return dg.value & 0x0f;
}

int digi_playingsample(void)
{
  return dg.active ? dg.smp : 0;
}

int digi_position(void)
{
  return dg.active ? dg.pos : -1;
}

// ---------------------------------------------------------------------------
// Built-in sample library (res/digilib.bin, made by tools/mksamples.py)
// ---------------------------------------------------------------------------

#include "gres.h"

typedef struct
{
  char folder[48];          // "" = top level, else e.g. "Chris Huelsbeck/Bad Cat"
  char name[DIGI_NAMELEN];
  int rate, basenote, loop, loopstart, length;
  const signed char *data;
} LIBSAMPLE;

#define MAX_LIBSAMPLES 128
static LIBSAMPLE libsmp[MAX_LIBSAMPLES];
static int libcount = -1;

// DGL1: the synthesised samples (top level); DGL2: samples in folders
static void libload(const char *file)
{
  int len = 0, pos, n, i, v2;
  const unsigned char *b = res_getfile(file, &len);
  if ((!b) || (len < 6)) return;
  if (!memcmp(b, "DGL1", 4)) { v2 = 0; n = b[4]; pos = 5; }
  else if (!memcmp(b, "DGL2", 4)) { v2 = 1; n = b[4] | (b[5] << 8); pos = 6; }
  else return;
  for (i = 0; (i < n) && (libcount < MAX_LIBSAMPLES); i++)
  {
    LIBSAMPLE *l = &libsmp[libcount];
    memset(l->folder, 0, sizeof l->folder);
    if (v2)
    {
      if (pos + 48 > len) break;
      memcpy(l->folder, b + pos, 47);
      pos += 48;
    }
    if (pos + 36 > len) break;
    memcpy(l->name, b + pos, DIGI_NAMELEN);
    l->name[DIGI_NAMELEN - 1] = 0;
    l->rate = rd16(b + pos + 24);
    l->basenote = b[pos + 26];
    l->loop = b[pos + 27];
    l->loopstart = rd32(b + pos + 28);
    l->length = rd32(b + pos + 32);
    pos += 36;
    if (pos + l->length > len) break;
    l->data = (const signed char *)(b + pos);
    pos += l->length;
    libcount++;
  }
}

static void libinit(void)
{
  if (libcount >= 0) return;
  libcount = 0;
  libload("digilib.bin");
  libload("digilib2.bin");
}

int digi_libcount(void)
{
  libinit();
  return libcount;
}

const char *digi_libfolder(int i)
{
  libinit();
  if ((i < 0) || (i >= libcount)) return "";
  return libsmp[i].folder;
}

const char *digi_libname(int i)
{
  libinit();
  if ((i < 0) || (i >= libcount)) return "";
  return libsmp[i].name;
}

int digi_liblength(int i)
{
  libinit();
  if ((i < 0) || (i >= libcount)) return 0;
  return libsmp[i].length;
}

int digi_librate(int i)
{
  libinit();
  if ((i < 0) || (i >= libcount)) return 0;
  return libsmp[i].rate;
}

int digi_libload(int i, int s)
{
  LIBSAMPLE *l;
  libinit();
  if ((i < 0) || (i >= libcount) || (s <= 0) || (s >= MAX_DIGI)) return 0;
  l = &libsmp[i];
  digisample[s].loop = 0;
  digisample[s].loopstart = 0;
  if (!digi_setsample(s, l->name, l->data, l->length, l->rate)) return 0;
  digisample[s].basenote = l->basenote;
  digisample[s].volume = 100;
  digisample[s].loop = l->loop ? 1 : 0;
  digisample[s].loopstart = l->loopstart & ~1;
  digi_dirty(s);
  return 1;
}

// find a library sample by name (-1 = not found)
int digi_libfind(const char *name)
{
  int i;
  libinit();
  for (i = 0; i < libcount; i++)
    if (!strcmp(libsmp[i].name, name)) return i;
  return -1;
}

// ---------------------------------------------------------------------------
// Sample tools
// ---------------------------------------------------------------------------

void digi_normalize(int s)
{
  int c, peak = 1;
  DIGISAMPLE *d;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  for (c = 0; c < d->length; c++)
  {
    int a = d->data[c] < 0 ? -d->data[c] : d->data[c];
    if (a > peak) peak = a;
  }
  for (c = 0; c < d->length; c++)
  {
    int v = d->data[c] * 127 / peak;
    d->data[c] = v < -128 ? -128 : (v > 127 ? 127 : v);
  }
  digi_dirty(s);
}

void digi_reverse(int s)
{
  int a, b;
  DIGISAMPLE *d;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  for (a = 0, b = d->length - 1; a < b; a++, b--)
  {
    signed char t = d->data[a];
    d->data[a] = d->data[b];
    d->data[b] = t;
  }
  digi_dirty(s);
}

// resample the data to a new rate (the pitch stays the same, memory changes)
int digi_resample(int s, int newrate)
{
  DIGISAMPLE *d;
  int n, c;
  signed char *nd;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return 0;
  if (newrate < 1000) newrate = 1000;
  if (newrate > 20000) newrate = 20000;
  d = &digisample[s];
  n = (int)((double)d->length * newrate / d->rate);
  if (n < 2) n = 2;
  if (n > DIGI_MAXLEN) n = DIGI_MAXLEN;
  nd = (signed char *)malloc(n);
  if (!nd) return 0;
  for (c = 0; c < n; c++)
  {
    double a = (double)c * d->rate / newrate, b = (double)(c + 1) * d->rate / newrate;
    int i0 = (int)a, i1 = (int)b, i, cnt = 0;
    int sum = 0;
    if (i1 <= i0) i1 = i0 + 1;
    for (i = i0; (i < i1) && (i < d->length); i++) { sum += d->data[i]; cnt++; }
    nd[c] = cnt ? sum / cnt : 0;
  }
  d->loopstart = (int)((double)d->loopstart * newrate / d->rate) & ~1;
  if (d->loopstart >= n) { d->loopstart = 0; d->loop = 0; }
  free(d->data);
  d->data = nd;
  d->length = n;
  d->rate = newrate;
  digi_dirty(s);
  return 1;
}

// cut the quiet end (below 1/16 of the peak, i.e. below one 4 bit step)
void digi_trim(int s)
{
  DIGISAMPLE *d;
  int c, peak = 1, end;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  for (c = 0; c < d->length; c++)
  {
    int a = d->data[c] < 0 ? -d->data[c] : d->data[c];
    if (a > peak) peak = a;
  }
  end = d->length;
  while ((end > 2) && (abs(d->data[end - 1]) * d->volume / 100 < 8)) end--;
  if (end < d->length)
  {
    d->length = (end + 1) & ~1;
    if (d->length > end) d->data[end] = 0;
    if (d->loopstart >= d->length) { d->loopstart = 0; d->loop = 0; }
    digi_dirty(s);
  }
}

// keep only the samples a..b-1 (crop to a selection)
void digi_crop(int s, int a, int b)
{
  DIGISAMPLE *d;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  if (a < 0) a = 0;
  if (b > d->length) b = d->length;
  if (b - a < 2) return;
  memmove(d->data, d->data + a, b - a);
  d->length = b - a;
  d->loopstart -= a;
  if ((d->loopstart < 0) || (d->loopstart >= d->length - 1)) { d->loopstart = 0; d->loop = 0; }
  d->loopstart &= ~1;
  digi_dirty(s);
}

// remove the samples a..b-1
void digi_cutrange(int s, int a, int b)
{
  DIGISAMPLE *d;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  if (a < 0) a = 0;
  if (b > d->length) b = d->length;
  if ((b <= a) || (d->length - (b - a) < 2)) return;
  memmove(d->data + a, d->data + b, d->length - b);
  d->length -= b - a;
  if (d->loopstart >= b) d->loopstart -= b - a;
  else if (d->loopstart >= a) d->loopstart = a;
  if (d->loopstart >= d->length - 1) { d->loopstart = 0; d->loop = 0; }
  d->loopstart &= ~1;
  digi_dirty(s);
}

// shorten to n samples; the last part fades out so that it ends without a click
void digi_setlength(int s, int n)
{
  DIGISAMPLE *d;
  int c, f;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  if (n < 2) n = 2;
  if (n >= d->length) return;
  d->length = n;
  f = n / 5;
  if (f > d->rate / 50) f = d->rate / 50;      // at most 20 ms
  if (f < 1) f = 1;
  for (c = 0; c < f; c++)
    d->data[n - f + c] = d->data[n - f + c] * (f - c) / f;
  if (d->loopstart >= d->length - 1) { d->loopstart = 0; d->loop = 0; }
  digi_dirty(s);
}

void digi_fadeout(int s)
{
  DIGISAMPLE *d;
  int c;
  if ((s <= 0) || (s >= MAX_DIGI) || (!digisample[s].length)) return;
  d = &digisample[s];
  for (c = 0; c < d->length; c++)
    d->data[c] = d->data[c] * (d->length - c) / d->length;
  digi_dirty(s);
}

// ---------------------------------------------------------------------------
// Snapshots of the samples (previews and cancel of the generators)
// ---------------------------------------------------------------------------

typedef struct
{
  DIGISAMPLE s[MAX_DIGI];
  unsigned char ins[MAX_INSTR];
  int mode;
} DIGISNAP;

void *digi_save(void)
{
  DIGISNAP *d = (DIGISNAP *)calloc(1, sizeof(DIGISNAP));
  int s;
  if (!d) return NULL;
  for (s = 1; s < MAX_DIGI; s++)
  {
    d->s[s] = digisample[s];
    d->s[s].data = NULL;
    if (digisample[s].length)
    {
      d->s[s].data = (signed char *)malloc(digisample[s].length);
      if (d->s[s].data) memcpy(d->s[s].data, digisample[s].data, digisample[s].length);
      else d->s[s].length = 0;
    }
  }
  memcpy(d->ins, digiinstr, sizeof digiinstr);
  d->mode = digimode | (digidepth << 4);
  return d;
}

void digi_restore(const void *p)
{
  const DIGISNAP *d = (const DIGISNAP *)p;
  int s;
  if (!d) return;
  digi_stoppreview();
  digi_reset();
  for (s = 1; s < MAX_DIGI; s++)
  {
    free(digisample[s].data);
    digisample[s] = d->s[s];
    digisample[s].data = NULL;
    if (d->s[s].length)
    {
      digisample[s].data = (signed char *)malloc(d->s[s].length);
      if (digisample[s].data) memcpy(digisample[s].data, d->s[s].data, d->s[s].length);
      else digisample[s].length = 0;
    }
    digi_dirty(s);
  }
  memcpy(digiinstr, d->ins, sizeof digiinstr);
  digimode = d->mode & 0x0f;
  digidepth = ((d->mode >> 4) & 3) == DIGIDEPTH_FULL ? DIGIDEPTH_FULL : DIGIDEPTH_CLEAN;
}

void digi_freesnap(void *p)
{
  DIGISNAP *d = (DIGISNAP *)p;
  int s;
  if (!d) return;
  for (s = 1; s < MAX_DIGI; s++) free(d->s[s].data);
  free(d);
}
