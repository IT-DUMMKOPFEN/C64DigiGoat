//
// C64 DigiGoat - sample panel actions, sample editor and sample library
//

#include <dirent.h>
#include <sys/stat.h>
#include "goattrk2.h"
#ifdef __WIN32__
#include <windows.h>
#include <shlobj.h>
#endif
#include "gres.h"

extern int win_quitted;

// selection in the waveform of the sample editor (-1: none) and one undo step
static int selslot = 0, sela = -1, selb = -1, seldrag = 0;

void sample_play(int s, int note)
{
  snd_lock();
  digi_preview(s, note);
  snd_unlock();
}

void sample_stop(void)
{
  snd_lock();
  digi_stoppreview();
  snd_unlock();
}

static int instrempty(int i)
{
  INSTR *p = &instr[i];
  return (!p->ad) && (!p->sr) && (!p->ptr[0]) && (!p->ptr[1]) && (!p->ptr[2]) && (!p->ptr[3]) &&
         (!p->vibdelay) && (!p->name[0]) && (!digiinstr[i]);
}

// A digi instrument for sample s: an existing one, else the first free slot.
// Returns the instrument number or 0.
int sample_digiinstrument(int s, int create)
{
  int i;
  for (i = 1; i < MAX_INSTR - 1; i++)
    if ((digi_isinstrument(i)) && (digi_instrsample(i) == s)) return i;
  if (!create) return 0;
  for (i = 1; i < MAX_INSTR - 1; i++)
  {
    if (instrempty(i))
    {
      if (digi_makeinstrument(i, s))
      {
        songmodified = 1;
        return i;
      }
      return 0;
    }
  }
  return 0;
}

void sample_makeinstrument(void)
{
  int i;
  char buf[100];
  if (!digisample[digicursample].length)
  {
    setstatusmessage("The sample slot is empty - load a sample first");
    return;
  }
  i = sample_digiinstrument(digicursample, 0);
  if (i)
  {
    snprintf(buf, sizeof buf, "Instrument %02X already plays sample %02X", i, digicursample);
    editorInfo.einum = i;
    setstatusmessage(buf);
    return;
  }
  i = sample_digiinstrument(digicursample, 1);
  if (!i)
  {
    setstatusmessage("No free instrument slot (or the wavetable is full)");
    return;
  }
  editorInfo.einum = i;
  editorInfo.epchn = DIGI_CHN;
  snprintf(buf, sizeof buf, "Digi instrument %02X plays sample %02X (%s) - enter notes on the DIGI track", i, digicursample, digisample[digicursample].name);
  setstatusmessage(buf);
}

// after loading a sample: make sure a digi instrument plays it and select it,
// so that it can be used on the DIGI track right away
static void autoinstrument(char *buf, int size)
{
  int i = sample_digiinstrument(digicursample, 1);
  size_t l = strlen(buf);
  if (i)
  {
    editorInfo.einum = i;
    snprintf(buf + l, size - l, " - digi instrument %02X", i);
  }
  else
    snprintf(buf + l, size - l, " - no free instrument slot for it");
}

static int askrate(int def)
{
  static const char *opt[5] = {"4500 Hz", "5500 Hz", "6500 Hz", "7500 Hz", "8500 Hz"};
  static const int rates[5] = {4500, 5500, 6500, 7500, 8500};
  static const char *lines[4] = {
    "Sample rate on the C64",
    "Higher rates sound clearer, but need more memory and CPU time (the NMI).",
    "Drums: 7500 Hz. Bass, chords, voices: 5500-6500 Hz (they can be played higher).",
    "One second at 6500 Hz needs 3.2 KB of C64 memory (2 samples per byte)."};
  int c, d = 3;
  for (c = 0; c < 5; c++) if (rates[c] == def) d = c;
  c = dlg_choose("LOAD WAV", lines, 4, opt, 5, d);
  if (c < 0) return 0;
  return rates[c];
}

// A WAV dropped onto the window: into the sample slot under the pointer
// (else the current one), converted down to a fitting C64 rate
void sample_dropwav(const char *file, int mx, int my)
{
  int slot = digicursample, rate, sr = 0;
  const char *name = file, *p;
  for (p = file; *p; p++) if ((*p == '/') || (*p == '\\')) name = p + 1;
  if ((my > MEM_ROWS_Y) && (my <= MEM_ROWS_Y + 7) && (mx > COLA_X) && (mx < COLA_X + 1 + 5 * 9))
  {
    int s = ((mx - COLA_X - 1) / 9) * 7 + (my - MEM_ROWS_Y - 1) + 1;
    if ((s >= 1) && (s < MAX_DIGI)) slot = s;
  }
  if (slot < 1) slot = 1;
  rate = digi_autorate(file);
  digi_wavinfo(file, &sr, NULL);
  snd_lock();
  if ((rate) && (digi_loadwav(file, slot, rate)))
  {
    char buf[200];
    digisample[slot].loop = 0;
    digisample[slot].loopstart = 0;
    digisample[slot].basenote = DIGI_DEFNOTE;
    digisample[slot].volume = 100;
    snd_unlock();
    digicursample = slot;
    songmodified = 1;
    snprintf(buf, sizeof buf, "Dropped %.50s into sample %02X: %d Hz%s, %d bytes on the C64", name, slot, rate,
      sr > rate ? " (converted down)" : "", digi_bytes(slot));
    autoinstrument(buf, sizeof buf);
    setstatusmessage(buf);
  }
  else
  {
    snd_unlock();
    setstatusmessage("Could not load the WAV file (PCM 8/16/24/32 bit or float, at least 1000 Hz)");
  }
}

void sample_loadwav(void)
{
  static char wavname[MAX_FILENAME] = "";
  static char wavpath[MAX_PATHNAME] = "";
  char title[100];
  int rate;
  if (!wavpath[0]) getcwd(wavpath, MAX_PATHNAME);
  snprintf(title, sizeof title, "LOAD WAV INTO SAMPLE %02X (8-32 bit, mono or stereo)", digicursample);
  if (!fileselector(wavname, wavpath, "*.wav", title, 0)) return;
  rate = askrate(7500);
  if (!rate) return;
  snd_lock();
  digisample[digicursample].loop = 0;
  digisample[digicursample].loopstart = 0;
  if (digi_loadwav(wavname, digicursample, rate))
  {
    digisample[digicursample].basenote = DIGI_DEFNOTE;
    digisample[digicursample].volume = 100;
    snd_unlock();
    songmodified = 1;
    {
      char buf[200];
      snprintf(buf, sizeof buf, "Loaded %s into sample %02X: %d samples at %d Hz, %d bytes on the C64",
        wavname, digicursample, digisample[digicursample].length, rate, digi_bytes(digicursample));
      autoinstrument(buf, sizeof buf);
      setstatusmessage(buf);
    }
  }
  else
  {
    snd_unlock();
    setstatusmessage("Could not load the WAV file (PCM 8/16/24/32 bit or float, at least 1000 Hz)");
  }
}

static void samplewaveform(int id, int x, int y, int cw, int ch, int s, int markloop)
{
  int sa = ((markloop) && (s == selslot) && (sela >= 0)) ? (sela < selb ? sela : selb) : -1;
  int sb = ((markloop) && (s == selslot) && (sela >= 0)) ? (sela < selb ? selb : sela) : -1;
  unsigned *wb = fxcanvas_begin(id, cw, ch);
  DIGISAMPLE *ds = &digisample[s];
  unsigned bg = theme_color(theme, 0);
  unsigned fg = theme_color(theme, C_RB4);
  unsigned q4 = theme_color(theme, C_RB5);
  unsigned grid = theme_color(theme, C_LINE);
  unsigned lp = theme_color(theme, C_RB3);
  unsigned pos = theme_color(theme, C_RB1);
  unsigned selbg = theme_color(theme, C_SELECT);
  int w = cw * 16, h = ch * 32, px, py;
  int playpos = (digi_playingsample() == s) ? digi_position() : -1;
  unsigned char *nib = NULL;
  if (!wb) return;
  for (py = 0; py < h; py++)
    for (px = 0; px < w; px++)
      wb[py * w + px] = (py == h / 2) ? grid : bg;
  if (ds->length)
  {
    nib = (unsigned char *)malloc(ds->length + 2);
    if (nib) digi_nibbles(s, nib);
    for (px = 0; px < w; px++)
    {
      int a = (int)((long long)px * ds->length / w), b = (int)((long long)(px + 1) * ds->length / w);
      int lo = 127, hi = -128, i, nlo = 15, nhi = 0;
      int inloop = ds->loop && (a >= ds->loopstart);
      if (b <= a) b = a + 1;
      if ((sa >= 0) && (b > sa) && (a < sb))
        for (py = 0; py < h; py++) if (py != h / 2) wb[py * w + px] = selbg;
      for (i = a; (i < b) && (i < ds->length); i++)
      {
        int v = ds->data[i] * ds->volume / 100;
        if (v > 127) v = 127;
        if (v < -128) v = -128;
        if (v < lo) lo = v;
        if (v > hi) hi = v;
        if (nib)
        {
          if (nib[i] < nlo) nlo = nib[i];
          if (nib[i] > nhi) nhi = nib[i];
        }
      }
      {
        // the 8 bit original (light) and the 4 bit C64 version (outline)
        int y0 = h / 2 - hi * (h / 2 - 2) / 128, y1 = h / 2 - lo * (h / 2 - 2) / 128;
        for (py = y0; py <= y1; py++)
          if ((py >= 0) && (py < h)) wb[py * w + px] = inloop ? lp : fg;
        if (nib)
        {
          int n0 = h / 2 - (nhi - 8) * (h / 2 - 2) / 8, n1 = h / 2 - (nlo - 8) * (h / 2 - 2) / 8;
          if ((n0 >= 0) && (n0 < h)) wb[n0 * w + px] = q4;
          if ((n1 >= 0) && (n1 < h)) wb[n1 * w + px] = q4;
        }
      }
      if ((markloop) && (ds->loop) && (ds->loopstart >= a) && (ds->loopstart < b))
        for (py = 0; py < h; py++) wb[py * w + px] = lp;
      if ((playpos >= a) && (playpos < b))
        for (py = 0; py < h; py++) wb[py * w + px] = pos;
    }
    free(nib);
  }
  fxcanvas_draw(id, x, y);
}

// ---------------------------------------------------------------------------
// Sample library
// ---------------------------------------------------------------------------

// The library has folders: the synthesised samples are at the top level,
// the Chris Huelsbeck samples in "Chris Huelsbeck/<song>".

// "My Samples": the user's own WAV files from a folder in the documents
// (sub folders too), loaded and converted to a fitting C64 rate when taken.

#define MYSAMPLES "My Samples"
#define MAX_USERSMP 400
typedef struct
{
  char folder[64];
  char name[DIGI_NAMELEN];
  char path[MAX_PATHNAME];
  int rate, length;
} USERSMP;
static USERSMP usersmp[MAX_USERSMP];
static int usercount = 0;
static char mysamplesdir[MAX_PATHNAME] = "";

static void mkdirone(const char *p)
{
#ifdef __WIN32__
  mkdir(p);
#else
  mkdir(p, 0755);
#endif
}

// <Documents>/C64 DigiGoat/My Samples (created when the library is opened)
static const char *mysamplespath(void)
{
  char base[MAX_PATHNAME] = "";
  struct stat st;
  if (mysamplesdir[0]) return mysamplesdir;
#ifdef __WIN32__
  if (!SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, base)))
  {
    const char *h = getenv("USERPROFILE");
    snprintf(base, sizeof base, "%s", h ? h : ".");
  }
  snprintf(mysamplesdir, sizeof mysamplesdir, "%s\\C64 DigiGoat", base);
  mkdirone(mysamplesdir);
  strncat(mysamplesdir, "\\My Samples", sizeof mysamplesdir - strlen(mysamplesdir) - 1);
#else
  {
    const char *h = getenv("HOME");
    snprintf(base, sizeof base, "%s/Documents", h ? h : ".");
    if ((stat(base, &st)) || (!S_ISDIR(st.st_mode))) snprintf(base, sizeof base, "%s", h ? h : ".");
  }
  snprintf(mysamplesdir, sizeof mysamplesdir, "%s/C64 DigiGoat", base);
  mkdirone(mysamplesdir);
  strncat(mysamplesdir, "/My Samples", sizeof mysamplesdir - strlen(mysamplesdir) - 1);
#endif
  mkdirone(mysamplesdir);
  return mysamplesdir;
}

static void userscan(const char *dir, const char *folder, int depth)
{
  DIR *d = opendir(dir);
  struct dirent *de;
  if (!d) return;
  while (((de = readdir(d))) && (usercount < MAX_USERSMP))
  {
    char p[MAX_PATHNAME];
    struct stat st;
    int len = strlen(de->d_name);
    if (de->d_name[0] == '.') continue;
    snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
    if (stat(p, &st)) continue;
    if (S_ISDIR(st.st_mode))
    {
      char f[64];
      if (depth >= 3) continue;
      snprintf(f, sizeof f, "%s/%s", folder, de->d_name);
      if (strlen(f) < sizeof f - 1) userscan(p, f, depth + 1);
    }
    else if ((len > 4) && (!cmpname(de->d_name + len - 4, ".wav")))
    {
      USERSMP *u = &usersmp[usercount];
      int sr = 0;
      double sec = 0;
      if (!digi_wavinfo(p, &sr, &sec)) continue;
      snprintf(u->folder, sizeof u->folder, "%s", folder);
      snprintf(u->name, sizeof u->name, "%.*s", len - 4 < DIGI_NAMELEN - 1 ? len - 4 : DIGI_NAMELEN - 1, de->d_name);
      snprintf(u->path, sizeof u->path, "%s", p);
      u->rate = digi_autorate(p);
      u->length = (int)(sec * u->rate);
      if (u->length > DIGI_MAXLEN) u->length = DIGI_MAXLEN;
      usercount++;
    }
  }
  closedir(d);
}

static int usercmp(const void *a, const void *b)
{
  const USERSMP *x = (const USERSMP *)a, *y = (const USERSMP *)b;
  int c = strcmp(x->folder, y->folder);
  return c ? c : cmpname((char *)x->name, (char *)y->name);
}

static void userrescan(void)
{
  usercount = 0;
  userscan(mysamplespath(), MYSAMPLES, 0);
  qsort(usersmp, usercount, sizeof(USERSMP), usercmp);
}

// one index space: the built-in library first, then "My Samples"
static int entcount(void) { return digi_libcount() + usercount; }
static int entuser(int i) { return i >= digi_libcount() ? i - digi_libcount() : -1; }
static const char *entfolder(int i) { int u = entuser(i); return u >= 0 ? usersmp[u].folder : digi_libfolder(i); }
static const char *entname(int i) { int u = entuser(i); return u >= 0 ? usersmp[u].name : digi_libname(i); }
static int entrate(int i) { int u = entuser(i); return u >= 0 ? usersmp[u].rate : digi_librate(i); }
static int entlength(int i) { int u = entuser(i); return u >= 0 ? usersmp[u].length : digi_liblength(i); }
static int entload(int i, int slot)
{
  int u = entuser(i);
  if (u < 0) return digi_libload(i, slot);
  if (!digi_loadwav(usersmp[u].path, slot, usersmp[u].rate)) return 0;
  digisample[slot].loop = 0;
  digisample[slot].loopstart = 0;
  digisample[slot].basenote = DIGI_DEFNOTE;
  digisample[slot].volume = 100;
  return 1;
}

typedef struct { int kind, idx; char name[48]; } LIBITEM;   // kind 0 = up, 1 = folder, 2 = sample, 3 = hint
#define LIBITEMS 520
static LIBITEM libitem[LIBITEMS];
static char libdir[64] = "";

static int libbuildview(void)
{
  int n = entcount(), cnt = 0, i, j;
  int dl = strlen(libdir);
  if (dl)
  {
    libitem[cnt].kind = 0;
    libitem[cnt].idx = -1;
    strcpy(libitem[cnt].name, "..");
    cnt++;
  }
  // "My Samples" is always there, first
  if (!dl)
  {
    libitem[cnt].kind = 1;
    libitem[cnt].idx = -1;
    strcpy(libitem[cnt].name, MYSAMPLES);
    cnt++;
  }
  // sub folders first (in library order)
  for (i = 0; i < n; i++)
  {
    const char *f = entfolder(i);
    char child[48];
    const char *rest;
    int k;
    if (dl)
    {
      if ((strncmp(f, libdir, dl)) || (f[dl] != '/')) continue;
      rest = f + dl + 1;
    }
    else
    {
      if (!f[0]) continue;
      rest = f;
    }
    for (k = 0; (rest[k]) && (rest[k] != '/') && (k < 47); k++) child[k] = rest[k];
    child[k] = 0;
    for (j = 0; j < cnt; j++)
      if ((libitem[j].kind == 1) && (!strcmp(libitem[j].name, child))) break;
    if ((j == cnt) && (cnt < LIBITEMS))
    {
      libitem[cnt].kind = 1;
      libitem[cnt].idx = i;
      strcpy(libitem[cnt].name, child);
      cnt++;
    }
  }
  // then the samples of this folder
  for (i = 0; (i < n) && (cnt < LIBITEMS); i++)
  {
    if (strcmp(entfolder(i), libdir)) continue;
    libitem[cnt].kind = 2;
    libitem[cnt].idx = i;
    snprintf(libitem[cnt].name, sizeof libitem[cnt].name, "%s", entname(i));
    cnt++;
  }
  if ((!strcmp(libdir, MYSAMPLES)) && (cnt == 1))
  {
    libitem[cnt].kind = 3;
    libitem[cnt].idx = -1;
    strcpy(libitem[cnt].name, "(empty - put WAV files into the folder: Open folder)");
    cnt++;
  }
  return cnt;
}

static void libgoup(char *from)
{
  char *p = strrchr(libdir, '/');
  if (from) strcpy(from, p ? p + 1 : libdir);
  if (p) *p = 0;
  else libdir[0] = 0;
}

void samplelibrary(void)
{
  int n, sel = 0, top = 0, c;
  int w = 78, h = 34;
  int x, y, rows;
  int done = 0;
  char back[64] = "";
  if (h > MAX_ROWS - 4) h = MAX_ROWS - 4;
  x = (MAX_COLUMNS - w) / 2;
  y = (MAX_ROWS - h) / 2;
  rows = h - 9;
  userrescan();
  n = libbuildview();
  key = rawkey = 0;
  while (!done)
  {
    int hit = -1, btn = -1, act = 0;
    char buf[120];
    LIBITEM *it;
    printstatus();
    dlg_drawframe(x, y, w, h, "DIGI SAMPLE LIBRARY");
    sprintf(buf, "Into sample slot %02X   SPACE = listen   RETURN = take / open   ESC = close", digicursample);
    printtext(x + 2, y + 1, MKCOL(7, C_PANEL), buf);
    snprintf(buf, sizeof buf, "Folder: /%s", libdir);
    printtext(x + 2, y + 3, MKCOL(14, C_PANEL), buf);
    if (sel < top) top = sel;
    if (sel >= top + rows) top = sel - rows + 1;
    if (top < 0) top = 0;
    for (c = 0; c < rows; c++)
    {
      int i = top + c, r = y + 5 + c, col, bg;
      if (i >= n) break;
      it = &libitem[i];
      if (it->kind == 3)
        snprintf(buf, sizeof buf, "     %s", it->name);
      else if (it->kind == 2)
        snprintf(buf, sizeof buf, "     %-24s %5d Hz %6d bytes ", it->name, entrate(it->idx), (entlength(it->idx) + 1) / 2);
      else if (it->kind == 1)
        snprintf(buf, sizeof buf, " >   %-24.24s                        ", it->name);
      else
        snprintf(buf, sizeof buf, " <   %-24s                        ", "..  (back)");
      col = (it->kind == 2) ? 8 : ((it->kind == 3) ? 3 : 15);
      bg = C_PANEL;
      if (i == sel) { col = C_BUTTONTEXT; bg = C_BUTTONHI; }
      printtext(x + 2, r, MKCOL(col, bg), buf);
      if ((mousey == r) && (mousex >= x + 2) && (mousex < x + 2 + (int)strlen(buf))) hit = i;
    }
    if (n > rows)
    {
      snprintf(buf, sizeof buf, "%d-%d of %d", top + 1, (top + rows < n) ? top + rows : n, n);
      printtext(x + w - 3 - (int)strlen(buf), y + 3, MKCOL(8, C_PANEL), buf);
    }
    if (!strncmp(libdir, MYSAMPLES, strlen(MYSAMPLES)))
    {
      char p[MAX_PATHNAME + 8];
      int room = w - 4, len;
      snprintf(p, sizeof p, "%s", mysamplespath());
      len = strlen(p);
      printtext(x + 2, y + h - 4, MKCOL(3, C_PANEL), len > room ? p + len - room : p);
    }
    {
      static const char *bl[5] = {"  Listen  ", "  Take  ", "  Close  ", " Open folder ", " Rescan "};
      int bx = x + 2;
      int nb = strncmp(libdir, MYSAMPLES, strlen(MYSAMPLES)) ? 3 : 5;
      for (c = 0; c < nb; c++)
      {
        printtext(bx, y + h - 2, MKCOL(C_BUTTONTEXT, C_BUTTON), bl[c]);
        if ((mousey == y + h - 2) && (mousex >= bx) && (mousex < bx + (int)strlen(bl[c]))) btn = c;
        bx += strlen(bl[c]) + 2;
      }
    }
    fliptoscreen();
    getkey();
    if (win_quitted) break;
    if ((mouseb & MOUSEB_LEFT) && (!prevmouseb))
    {
      if (hit >= 0)
      {
        if ((hit == sel) || (libitem[hit].kind != 2)) { sel = hit; btn = 1; }
        else
        {
          sel = hit;
          btn = 0;
        }
      }
      if (btn == 0) rawkey = KEY_SPACE;
      if (btn == 1) rawkey = KEY_ENTER;
      if (btn == 2) rawkey = KEY_ESC;
      if (btn == 3)
      {
        char url[MAX_PATHNAME + 16];
        const char *pp = mysamplespath();
#ifdef __WIN32__
        snprintf(url, sizeof url, "file:///%s", pp);
#else
        snprintf(url, sizeof url, "file://%s", pp);
#endif
        SDL_OpenURL(url);
        rawkey = 0;
      }
      if (btn == 4)
      {
        userrescan();
        n = libbuildview();
        if (sel >= n) sel = n - 1;
        rawkey = 0;
      }
    }
    if (mousewheel) { sel -= mousewheel * 3; mousewheel = 0; }
    if ((n <= 0) && (rawkey != KEY_ESC)) rawkey = (rawkey == KEY_BACKSPACE) ? rawkey : 0;
    it = (n > 0) ? &libitem[sel < n ? sel : n - 1] : NULL;
    switch (rawkey)
    {
      case KEY_UP: sel--; break;
      case KEY_DOWN: sel++; break;
      case KEY_PGUP: sel -= rows; break;
      case KEY_PGDN: sel += rows; break;
      case KEY_HOME: sel = 0; break;
      case KEY_END: sel = n - 1; break;
      case KEY_BACKSPACE:
      case KEY_LEFT:
        if (libdir[0]) act = 1;
        break;
      case KEY_RIGHT:
        if ((it) && (it->kind == 1)) act = 2;
        break;
      case KEY_SPACE:
        if (!it) break;
        if (it->kind == 3) break;
        if (it->kind != 2) { act = it->kind == 0 ? 1 : 2; break; }
      {
        // listen: a temporary copy in slot 31 would change the song, so
        // load into the current slot only when taken; play from a scratch slot
        int keep = digicursample;
        DIGISAMPLE save = digisample[MAX_DIGI - 1];
        snd_lock();
        digi_stoppreview();
        digisample[MAX_DIGI - 1].data = NULL;
        digisample[MAX_DIGI - 1].length = 0;
        entload(it->idx, MAX_DIGI - 1);
        snd_unlock();
        sample_play(MAX_DIGI - 1, -1);
        // wait until the preview is over (max. 2 s), then restore slot 31
        {
          Uint32 t0 = SDL_GetTicks();
          SDL_Delay(40);
          while ((digi_playingsample() == MAX_DIGI - 1) && (SDL_GetTicks() - t0 < 2000))
            SDL_Delay(10);
        }
        snd_lock();
        digi_stoppreview();
        digi_applypending();
        free(digisample[MAX_DIGI - 1].data);
        digisample[MAX_DIGI - 1] = save;
        digi_dirty(MAX_DIGI - 1);
        snd_unlock();
        digicursample = keep;
      }
      break;
      case KEY_ENTER:
      {
        char msg[120];
        if (!it) break;
        if (it->kind == 3) break;
        if (it->kind != 2) { act = it->kind == 0 ? 1 : 2; break; }
        snd_lock();
        entload(it->idx, digicursample);
        snd_unlock();
        songmodified = 1;
        snprintf(msg, sizeof msg, "Sample %02X: %s from the library", digicursample, entname(it->idx));
        autoinstrument(msg, sizeof msg);
        setstatusmessage(msg);
        done = 1;
      }
      break;
      case KEY_ESC: done = 1; break;
    }
    if (act == 1)
    {
      // one folder up, the cursor goes to the folder we came from
      libgoup(back);
      n = libbuildview();
      sel = 0;
      for (c = 0; c < n; c++)
        if ((libitem[c].kind == 1) && (!strcmp(libitem[c].name, back))) sel = c;
    }
    else if (act == 2)
    {
      char nd[64];
      snprintf(nd, sizeof nd, "%s%s%s", libdir, libdir[0] ? "/" : "", it->name);
      strcpy(libdir, nd);
      n = libbuildview();
      sel = top = 0;
    }
    if (sel >= n) sel = n - 1;
    if (sel < 0) sel = 0;
  }
  key = rawkey = 0;
}

// ---------------------------------------------------------------------------
// Sample editor
// ---------------------------------------------------------------------------

#define SE_MAXBTN 48
typedef struct { int x, y, w, id; } SEBTN;
static SEBTN sebtn[SE_MAXBTN];
static int numsebtn;

enum
{
  SE_NONE = 0, SE_NAME, SE_RATEM5, SE_RATEM1, SE_RATEP1, SE_RATEP5, SE_NOTEM, SE_NOTEP, SE_VOLM, SE_VOLP,
  SE_LOOP, SE_LSM, SE_LSMS, SE_LSP, SE_LSPS, SE_PLAY, SE_STOP, SE_LOAD, SE_SAVE, SE_LIB, SE_NORM,
  SE_REV, SE_FADE, SE_TRIM, SE_RESAMPLE, SE_CLEAR, SE_MAKEINS, SE_CLOSE, SE_WAVE,
  SE_CROP, SE_CUT, SE_SELALL, SE_LOOPSEL, SE_UNDO, SE_LENMS, SE_LEN50, SE_LEN80, SE_LEN120, SE_LEN200, SE_LEN300
};

static DIGISAMPLE undosmp;
static int undoslot = 0;

static void undo_save(int s)
{
  free(undosmp.data);
  undosmp = digisample[s];
  undosmp.data = NULL;
  undoslot = 0;
  if (!digisample[s].length) return;
  undosmp.data = (signed char *)malloc(digisample[s].length);
  if (!undosmp.data) return;
  memcpy(undosmp.data, digisample[s].data, digisample[s].length);
  undoslot = s;
}

static int undo_restore(void)
{
  int s = undoslot;
  DIGISAMPLE cur;
  if ((!s) || (!undosmp.data)) return 0;
  // swap: a second undo restores the edit again
  cur = digisample[s];
  digisample[s] = undosmp;
  undosmp = cur;
  digi_dirty(s);
  return s;
}

static void sebutton(int x, int y, const char *label, int id)
{
  int hover = (mousey == y) && (mousex >= x) && (mousex < x + (int)strlen(label));
  printtext(x, y, MKCOL(C_BUTTONTEXT, hover ? C_SELECT : C_BUTTON), label);
  if (numsebtn < SE_MAXBTN)
  {
    sebtn[numsebtn].x = x;
    sebtn[numsebtn].y = y;
    sebtn[numsebtn].w = strlen(label);
    sebtn[numsebtn].id = id;
    numsebtn++;
  }
}

static int sehit(void)
{
  int c;
  for (c = 0; c < numsebtn; c++)
    if ((mousey == sebtn[c].y) && (mousex >= sebtn[c].x) && (mousex < sebtn[c].x + sebtn[c].w)) return sebtn[c].id;
  return SE_NONE;
}

static int pianonote(int k, int base)
{
  static const char *keys = "zsxdcvgbhnjm,l.;/";
  const char *p;
  if ((k >= 'A') && (k <= 'Z')) k += 32;
  if (!k) return -1;
  p = strchr(keys, k);
  if (!p) return -1;
  return (base / 12) * 12 + (int)(p - keys);
}

void sampleeditor(void)
{
  int w = 124, h = 36;
  int x = (MAX_COLUMNS - w) / 2, y = (MAX_ROWS - h) / 2 - 1;
  int done = 0;
  int wavex = x + 44, wavey = y + 3, wavecw = 78, wavech = 7;
  char buf[200];
  int c;

  if ((digicursample < 1) || (digicursample >= MAX_DIGI)) digicursample = 1;
  key = rawkey = 0;
  while (!done)
  {
    DIGISAMPLE *ds = &digisample[digicursample];
    int act = SE_NONE, slothit = 0;
    int ry;
    int clicked = (mouseb & MOUSEB_LEFT) && (!prevmouseb);
    numsebtn = 0;

    printstatus();
    sprintf(buf, "SAMPLE EDITOR - SLOT %02X", digicursample);
    dlg_drawframe(x, y, w, h, buf);

    // slots
    printtext(x + 2, y + 2, MKCOL(15, C_PANEL), "SAMPLE SLOTS");
    for (c = 1; c < MAX_DIGI; c++)
    {
      int col = (c - 1) / 16, row = (c - 1) % 16;
      int sx = x + 2 + col * 20, sy = y + 3 + row;
      int sel = (c == digicursample);
      if (digisample[c].length) sprintf(buf, "%02X %-16.16s", c, digisample[c].name);
      else sprintf(buf, "%02X -               ", c);
      printtext(sx, sy, MKCOL(sel ? C_BUTTONTEXT : (digisample[c].length ? 8 : 3), sel ? C_BUTTONHI : C_PANEL), buf);
      if ((mousey == sy) && (mousex >= sx) && (mousex < sx + 19)) slothit = c;
    }
    sprintf(buf, "Total %5d bytes on the C64", digi_totalbytes());
    printtext(x + 2, y + 20, MKCOL(7, C_PANEL), buf);
    printtext(x + 2, y + 22, MKCOL(7, C_PANEL), "Keys:");
    printtext(x + 2, y + 23, MKCOL(7, C_PANEL), "Z S X D C ... M  play notes");
    printtext(x + 2, y + 24, MKCOL(7, C_PANEL), "SPACE play   UP/DOWN slot");
    printtext(x + 2, y + 25, MKCOL(7, C_PANEL), "ESC close");
    printtext(x + 2, y + 27, MKCOL(7, C_PANEL), "Drag over the waveform to");
    printtext(x + 2, y + 28, MKCOL(7, C_PANEL), "mark a part: Crop / Cut.");
    printtext(x + 2, y + 29, MKCOL(7, C_PANEL), "CTRL+Z undo");
    printtext(x + 2, y + 31, MKCOL(7, C_PANEL), "Light: original 8 bit,");
    printtext(x + 2, y + 32, MKCOL(7, C_PANEL), "outline: 4 bit on the C64.");

    // waveform
    printtext(wavex, y + 2, MKCOL(15, C_PANEL), ds->length ? ds->name : "(empty slot)");
    samplewaveform(0, wavex, wavey, wavecw, wavech, digicursample, 1);

    // parameters
    ry = wavey + wavech + 1;
    printtext(wavex, ry, MKCOL(7, C_PANEL), "Name");
    sprintf(buf, " %-22s ", ds->name);
    sebutton(wavex + 12, ry, buf, SE_NAME);
    ry += 2;
    printtext(wavex, ry, MKCOL(7, C_PANEL), "Rate");
    sprintf(buf, "%5d Hz", ds->rate);
    printtext(wavex + 12, ry, MKCOL(15, C_PANEL), buf);
    sebutton(wavex + 22, ry, " -500 ", SE_RATEM5);
    sebutton(wavex + 29, ry, " -100 ", SE_RATEM1);
    sebutton(wavex + 36, ry, " +100 ", SE_RATEP1);
    sebutton(wavex + 43, ry, " +500 ", SE_RATEP5);
    printtext(wavex + 51, ry, MKCOL(7, C_PANEL), "speed at the base note");
    ry++;
    printtext(wavex, ry, MKCOL(7, C_PANEL), "Base note");
    printtext(wavex + 12, ry, MKCOL(15, C_PANEL), notename[ds->basenote]);
    sebutton(wavex + 22, ry, " " GS_PREV " ", SE_NOTEM);
    sebutton(wavex + 26, ry, " " GS_NEXT " ", SE_NOTEP);
    printtext(wavex + 51, ry, MKCOL(7, C_PANEL), "note that plays at the rate");
    ry++;
    printtext(wavex, ry, MKCOL(7, C_PANEL), "Volume");
    sprintf(buf, "%3d %%", ds->volume);
    printtext(wavex + 12, ry, MKCOL(15, C_PANEL), buf);
    sebutton(wavex + 22, ry, " -10 ", SE_VOLM);
    sebutton(wavex + 28, ry, " +10 ", SE_VOLP);
    printtext(wavex + 51, ry, MKCOL(7, C_PANEL), "gain for the 4 bit version");
    ry++;
    printtext(wavex, ry, MKCOL(7, C_PANEL), "Loop");
    sebutton(wavex + 12, ry, ds->loop ? " on  " : " off ", SE_LOOP);
    sprintf(buf, "start %5d", ds->loopstart);
    printtext(wavex + 22, ry, MKCOL(ds->loop ? 15 : 3, C_PANEL), buf);
    sebutton(wavex + 34, ry, " " GS_PREV GS_PREV " ", SE_LSMS);
    sebutton(wavex + 39, ry, " " GS_PREV " ", SE_LSM);
    sebutton(wavex + 43, ry, " " GS_NEXT " ", SE_LSP);
    sebutton(wavex + 47, ry, " " GS_NEXT GS_NEXT " ", SE_LSPS);
    printtext(wavex + 53, ry, MKCOL(7, C_PANEL), "to the end of the sample");
    ry += 2;
    if (ds->length)
    {
      sprintf(buf, "Length %d samples = %d ms at the base note, %d bytes on the C64",
        ds->length, (int)(ds->length * 1000LL / ds->rate), digi_bytes(digicursample));
      printtext(wavex, ry, MKCOL(8, C_PANEL), buf);
      ry++;
      c = sample_digiinstrument(digicursample, 0);
      if (c) sprintf(buf, "Played by digi instrument %02X (%s)", c, instr[c].name);
      else sprintf(buf, "No digi instrument plays this sample yet: \"Make Digi Ins\"");
      printtext(wavex, ry, MKCOL(c ? 8 : 4, C_PANEL), buf);
    }
    ry++;
    if ((ds->length) && (selslot == digicursample) && (sela >= 0) && (sela != selb))
    {
      int a = sela < selb ? sela : selb, b = sela < selb ? selb : sela;
      sprintf(buf, "Marked: %d - %d ms (%d samples)          ", (int)(a * 1000LL / ds->rate), (int)(b * 1000LL / ds->rate), b - a);
      printtext(wavex, ry, MKCOL(15, C_PANEL), buf);
    }
    else
      printtext(wavex, ry, MKCOL(3, C_PANEL), "Nothing marked - drag over the waveform                    ");
    ry += 2;
    {
      int bx = wavex;
      sebutton(bx, ry, " " GS_PLAY " Play ", SE_PLAY); bx += 10;
      sebutton(bx, ry, " " GS_STOP " Stop ", SE_STOP); bx += 10;
      sebutton(bx, ry, " Load WAV ", SE_LOAD); bx += 11;
      sebutton(bx, ry, " Save WAV ", SE_SAVE); bx += 11;
      sebutton(bx, ry, " Library ", SE_LIB); bx += 10;
      sebutton(bx, ry, " Make Digi Ins ", SE_MAKEINS); bx += 16;
      ry += 2;
      bx = wavex;
      sebutton(bx, ry, " Normalize ", SE_NORM); bx += 12;
      sebutton(bx, ry, " Reverse ", SE_REV); bx += 10;
      sebutton(bx, ry, " Fade out ", SE_FADE); bx += 11;
      sebutton(bx, ry, " Trim end ", SE_TRIM); bx += 11;
      sebutton(bx, ry, " Resample ", SE_RESAMPLE); bx += 11;
      sebutton(bx, ry, " Clear ", SE_CLEAR); bx += 8;
      ry += 2;
      bx = wavex;
      sebutton(bx, ry, " Crop ", SE_CROP); bx += 7;
      sebutton(bx, ry, " Cut ", SE_CUT); bx += 6;
      sebutton(bx, ry, " Mark all ", SE_SELALL); bx += 11;
      sebutton(bx, ry, " Loop marked ", SE_LOOPSEL); bx += 14;
      sebutton(bx, ry, " Undo ", SE_UNDO); bx += 7;
      ry += 2;
      bx = wavex;
      printtext(bx, ry, MKCOL(7, C_PANEL), "Shorten to"); bx += 11;
      sebutton(bx, ry, " 50 ms ", SE_LEN50); bx += 8;
      sebutton(bx, ry, " 80 ms ", SE_LEN80); bx += 8;
      sebutton(bx, ry, " 120 ms ", SE_LEN120); bx += 9;
      sebutton(bx, ry, " 200 ms ", SE_LEN200); bx += 9;
      sebutton(bx, ry, " 300 ms ", SE_LEN300); bx += 9;
      sebutton(bx, ry, " ... ms ", SE_LENMS); bx += 9;
      printtext(wavex, ry + 2, MKCOL(7, C_PANEL), "Short samples (like Bad Cat) keep the timing exact and free SID voice 3 sooner (8580 boost).");
      sebutton(x + w - 11, y + h - 2, " Close ", SE_CLOSE);
    }
    fliptoscreen();
    getkey();
    if (win_quitted) break;

    if (clicked) act = sehit();
    if ((clicked) && (slothit)) digicursample = slothit;
    if ((selslot != digicursample) || (sela > ds->length) || (selb > ds->length))
    {
      selslot = digicursample;
      sela = selb = -1;
      seldrag = 0;
    }
    if (ds->length)
    {
      int pos = (int)((long long)(mousepx - wavex * 16) * ds->length / (wavecw * 16));
      if (pos < 0) pos = 0;
      if (pos > ds->length) pos = ds->length;
      if ((clicked) && (mousey >= wavey) && (mousey < wavey + wavech) && (mousex >= wavex) && (mousex < wavex + wavecw))
      {
        seldrag = 1;
        sela = selb = pos;
      }
      else if ((seldrag) && (mouseb & MOUSEB_LEFT))
        selb = pos;
      else if (seldrag)
      {
        seldrag = 0;
        if (abs(selb - sela) < ds->length / (wavecw * 2) + 1)
        {
          // a plain click: no selection; with the loop on it sets the loop start
          if ((ds->loop) && (sela < ds->length - 2))
          {
            snd_lock();
            ds->loopstart = sela & ~1;
            digi_dirty(digicursample);
            snd_unlock();
            songmodified = 1;
          }
          sela = selb = -1;
        }
      }
    }
    if (mousewheel)
    {
      digicursample -= mousewheel;
      if (digicursample < 1) digicursample = 1;
      if (digicursample > MAX_DIGI - 1) digicursample = MAX_DIGI - 1;
    }
    switch (rawkey)
    {
      case KEY_ESC: act = SE_CLOSE; break;
      case KEY_Z: if ((ctrlpressed) || (metapressed)) act = SE_UNDO; break;
      case KEY_SPACE: act = SE_PLAY; break;
      case KEY_UP: if (digicursample > 1) digicursample--; break;
      case KEY_DOWN: if (digicursample < MAX_DIGI - 1) digicursample++; break;
      default:
      {
        int n = pianonote(key, ds->basenote);
        if ((n >= 0) && (n < MAX_NOTES)) sample_play(digicursample, n);
      }
      break;
    }
    ds = &digisample[digicursample];

    if (act != SE_NONE)
    {
      int changed = 1;
      snd_lock();
      // destructive edits can be undone
      if ((ds->length) && ((act == SE_NORM) || (act == SE_REV) || (act == SE_FADE) || (act == SE_TRIM) ||
          (act == SE_CROP) || (act == SE_CUT) || ((act >= SE_LEN50) && (act <= SE_LEN300))))
        undo_save(digicursample);
      {
        int a = sela < selb ? sela : selb, b = sela < selb ? selb : sela;
        int marked = (selslot == digicursample) && (sela >= 0) && (b - a >= 2);
        switch (act)
        {
          case SE_CROP:
          if (marked) { digi_crop(digicursample, a, b); sela = selb = -1; }
          else setstatusmessage("Mark a part of the waveform first (drag with the mouse)");
          break;
          case SE_CUT:
          if (marked) { digi_cutrange(digicursample, a, b); sela = selb = -1; }
          else setstatusmessage("Mark a part of the waveform first (drag with the mouse)");
          break;
          case SE_SELALL: selslot = digicursample; sela = 0; selb = ds->length; break;
          case SE_LOOPSEL:
          if (marked)
          {
            undo_save(digicursample);
            if (b < ds->length) digi_setlength(digicursample, b);
            ds->loop = 1;
            ds->loopstart = a & ~1;
            sela = selb = -1;
          }
          else setstatusmessage("Mark the part that should loop first");
          break;
          case SE_LEN50: digi_setlength(digicursample, ds->rate * 50 / 1000); break;
          case SE_LEN80: digi_setlength(digicursample, ds->rate * 80 / 1000); break;
          case SE_LEN120: digi_setlength(digicursample, ds->rate * 120 / 1000); break;
          case SE_LEN200: digi_setlength(digicursample, ds->rate * 200 / 1000); break;
          case SE_LEN300: digi_setlength(digicursample, ds->rate * 300 / 1000); break;
        }
      }
      switch (act)
      {
        case SE_RATEM5: ds->rate -= 500; break;
        case SE_RATEM1: ds->rate -= 100; break;
        case SE_RATEP1: ds->rate += 100; break;
        case SE_RATEP5: ds->rate += 500; break;
        case SE_NOTEM: if (ds->basenote > 0) ds->basenote--; break;
        case SE_NOTEP: if (ds->basenote < MAX_NOTES - 1) ds->basenote++; break;
        case SE_VOLM: ds->volume -= 10; break;
        case SE_VOLP: ds->volume += 10; break;
        case SE_LOOP: ds->loop ^= 1; break;
        case SE_LSM: ds->loopstart -= 2; break;
        case SE_LSP: ds->loopstart += 2; break;
        case SE_LSMS: ds->loopstart -= ds->length / 32; break;
        case SE_LSPS: ds->loopstart += ds->length / 32; break;
        case SE_NORM: digi_normalize(digicursample); break;
        case SE_REV: digi_reverse(digicursample); break;
        case SE_FADE: digi_fadeout(digicursample); break;
        case SE_TRIM: digi_trim(digicursample); break;
        case SE_CROP: case SE_CUT: case SE_LOOPSEL:
        case SE_LEN50: case SE_LEN80: case SE_LEN120: case SE_LEN200: case SE_LEN300: break;
        case SE_UNDO:
        {
          int u = undo_restore();
          if (u) { digicursample = u; ds = &digisample[u]; sela = selb = -1; setstatusmessage("Sample edit undone"); }
          else { changed = 0; setstatusmessage("Nothing to undo"); }
        }
        break;
        default: changed = 0; break;
      }
      if (ds->rate < 1000) ds->rate = 1000;
      if (ds->rate > 20000) ds->rate = 20000;
      if (ds->volume < 10) ds->volume = 10;
      if (ds->volume > 200) ds->volume = 200;
      ds->loopstart &= ~1;
      if (ds->loopstart < 0) ds->loopstart = 0;
      if ((ds->length) && (ds->loopstart > ds->length - 2)) ds->loopstart = (ds->length - 2) & ~1;
      if (changed) digi_dirty(digicursample);
      snd_unlock();
      if ((changed) && (ds->length)) songmodified = 1;

      switch (act)
      {
        case SE_CLOSE: done = 1; break;
        case SE_PLAY: sample_play(digicursample, -1); break;
        case SE_STOP: sample_stop(); break;
        case SE_LOAD: sample_loadwav(); break;
        case SE_LIB: samplelibrary(); break;
        case SE_MAKEINS: sample_makeinstrument(); break;
        case SE_LENMS:
        if (ds->length)
        {
          char val[16];
          snprintf(val, sizeof val, "%d", (int)(ds->length * 1000LL / ds->rate));
          if (dlg_edittext("SHORTEN SAMPLE", "Length in ms (at the base note)", val, 6, 1))
          {
            int ms = atoi(val);
            if (ms > 0)
            {
              undo_save(digicursample);
              snd_lock();
              digi_setlength(digicursample, (int)((long long)ds->rate * ms / 1000));
              snd_unlock();
              songmodified = 1;
            }
          }
        }
        break;
        case SE_NAME:
        if (ds->length)
        {
          char name[DIGI_NAMELEN];
          strcpy(name, ds->name);
          if (dlg_edittext("SAMPLE NAME", "Name", name, DIGI_NAMELEN - 1, 0))
          {
            strcpy(ds->name, name);
            songmodified = 1;
          }
        }
        break;
        case SE_SAVE:
        if (ds->length)
        {
          static char wavname[MAX_FILENAME] = "";
          static char wavpath[MAX_PATHNAME] = "";
          if (!wavpath[0]) getcwd(wavpath, MAX_PATHNAME);
          snprintf(wavname, sizeof wavname, "%s.wav", ds->name);
          if (fileselector(wavname, wavpath, "*.wav", "SAVE SAMPLE AS WAV", 3))
          {
            if (digi_savewav(wavname, digicursample)) setstatusmessage("Sample saved");
            else setstatusmessage("Could not save the WAV file");
          }
        }
        break;
        case SE_RESAMPLE:
        if (ds->length)
        {
          char val[16];
          snprintf(val, sizeof val, "%d", ds->rate / 2);
          if (dlg_edittext("RESAMPLE", "New rate (Hz)", val, 6, 1))
          {
            int r = atoi(val);
            snd_lock();
            digi_resample(digicursample, r);
            snd_unlock();
            songmodified = 1;
          }
        }
        break;
        case SE_CLEAR:
        if ((ds->length) && (dlg_confirm("Clear sample", "Remove this sample from the song?")))
        {
          snd_lock();
          digi_stoppreview();
          digi_clearsample(digicursample);
          snd_unlock();
          songmodified = 1;
        }
        break;
      }
    }
  }
  key = rawkey = 0;
}
