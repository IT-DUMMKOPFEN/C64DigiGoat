//
// C64 DigiGoat screen display routines
// (based on the GoatTracker v2 display code)
//

#define GDISPLAY_C

#include <math.h>
#include "goattrk2.h"
#include "gres.h"
#include "gpiano.h"

char *notename[] =
 {"C-0", "C#0", "D-0", "D#0", "E-0", "F-0", "F#0", "G-0", "G#0", "A-0", "A#0", "B-0",
  "C-1", "C#1", "D-1", "D#1", "E-1", "F-1", "F#1", "G-1", "G#1", "A-1", "A#1", "B-1",
  "C-2", "C#2", "D-2", "D#2", "E-2", "F-2", "F#2", "G-2", "G#2", "A-2", "A#2", "B-2",
  "C-3", "C#3", "D-3", "D#3", "E-3", "F-3", "F#3", "G-3", "G#3", "A-3", "A#3", "B-3",
  "C-4", "C#4", "D-4", "D#4", "E-4", "F-4", "F#4", "G-4", "G#4", "A-4", "A#4", "B-4",
  "C-5", "C#5", "D-5", "D#5", "E-5", "F-5", "F#5", "G-5", "G#5", "A-5", "A#5", "B-5",
  "C-6", "C#6", "D-6", "D#6", "E-6", "F-6", "F#6", "G-6", "G#6", "A-6", "A#6", "B-6",
  "C-7", "C#7", "D-7", "D#7", "E-7", "F-7", "F#7", "G-7", "G#7", "...", "---", "+++"};

char timechar[] = {':', ' '};

int timemin = 0;
int timesec = 0;
int timeframe = 0;
char statusmessage[256] = {0};
static char shownmessage[256] = {0};
static int messagetimer = 0;
int chnview = 0;
int ordchnview = 0;

UIBUTTON uibuttons[MAX_UIBUTTONS];
int numuibuttons = 0;

// Colors used for the pattern display
#define COL_ROWNUM MKCOL(3, 0)
#define COL_ROWNUMBEAT MKCOL(7, 0)

void ui_addbutton(int x, int y, int w, int id, int param)
{
  if (numuibuttons >= MAX_UIBUTTONS) return;
  uibuttons[numuibuttons].x = x;
  uibuttons[numuibuttons].y = y;
  uibuttons[numuibuttons].w = w;
  uibuttons[numuibuttons].id = id;
  uibuttons[numuibuttons].param = param;
  numuibuttons++;
}

int ui_hitbutton(int mx, int my, int *param)
{
  int c;
  for (c = numuibuttons - 1; c >= 0; c--)
  {
    if ((my == uibuttons[c].y) && (mx >= uibuttons[c].x) && (mx < uibuttons[c].x + uibuttons[c].w))
    {
      if (param) *param = uibuttons[c].param;
      return uibuttons[c].id;
    }
  }
  return BTN_NONE;
}

// Is there a < or > arrow glyph at this screen cell? Returns -1 for the
// left arrow (previous / decrease), 1 for the right arrow (next / increase)
// and 0 otherwise.
int ui_arrowat(int x, int y)
{
  unsigned c = getcell(x, y) & 0xffff;
  if (c == GL_PREV) return -1;
  if (c == GL_NEXT) return 1;
  return 0;
}

// A button: label drawn with button colors; "active" shows it highlighted
static int hoverbtn = 0;

// Short help for buttons, shown in the message line while the mouse is over them
static const char *buttonhint(int id)
{
  switch (id)
  {
    case BTN_NEW: return "New song (clears everything)";
    case BTN_OPEN: return "Load a song (.sng, .ggt) - F10";
    case BTN_SAVE: return "Save the song - F11 (CTRL+S saves directly into the same file; a .bak copy of the previous version is kept)";
    case BTN_INSLOAD: return "Load an instrument (.ins)";
    case BTN_INSSAVE: return "Save the current instrument (.ins)";
    case BTN_EXPORTSID: return "Export a .sid file for SID players (RSID with the digi player) - F9";
    case BTN_EXPORTPRG: return "Export a C64 program (.prg), optionally with a player screen";
    case BTN_EXPORTAUDIO: return "Export audio: WAV (also single voices) or MP3 - Ctrl+F9";
    case BTN_EXPORTVIDEO: return "Export an MP4 video (720p) with an oscilloscope for every voice";
    case BTN_THEME: return "Colour scheme: choose one of 23 looks (light, high contrast, dark), the screen shows it while you point at it";
    case BTN_HELP: return "Help: keys and commands - F12";
    case BTN_INFO: return "Version, author, credits and licenses";
    case BTN_UNDO: return "Undo the last change - Ctrl+Z";
    case BTN_MIDI: return "MIDI keyboard: choose the device and test it";
    case BTN_REDO: return "Redo - Ctrl+Y or Ctrl+Shift+Z";
    case BTN_KBDLAYOUT: return "Keyboard layout for shortcuts (EN: QWERTY, DE: QWERTZ - Z and Y swapped)";
    case BTN_LIBRARY: return "Instrument library: search, favourites, preview and load";
    case BTN_RANDOMINS: return "Random instrument generator (bass, drums, leads, pads, strings ...)";
    case BTN_STEREO: return "Editor playback: Mono or Stereo with 100%, 90%, 80% or 70% width (right click: back)";
    case BTN_ADSRGRAPH: return "ADSR envelope of the instrument (Attack/Decay and Sustain/Release)";
  }
  return NULL;
}

void ui_drawbutton(int x, int y, const char *label, int id, int param, int active)
{
  int w = strlen(label);
  int hover = (mousey == y) && (mousex >= x) && (mousex < x + w);
  if (hover) hoverbtn = id;
  int bg = active ? C_BUTTONHI : C_BUTTON;
  if ((hover) && (!active)) bg = C_SELECT;
  printtext(x, y, MKCOL(C_BUTTONTEXT, bg), label);
  ui_addbutton(x, y, w, id, param);
}

void setstatusmessage(const char *msg)
{
  strncpy(statusmessage, msg, sizeof statusmessage - 1);
  statusmessage[sizeof statusmessage - 1] = 0;
}

void formatsongtime(int frames, char *buf)
{
  int fps;
  int secs;
  if (editorInfo.multiplier)
    fps = (editorInfo.ntsc ? NTSCFRAMERATE : PALFRAMERATE) * editorInfo.multiplier;
  else
    fps = (editorInfo.ntsc ? NTSCFRAMERATE : PALFRAMERATE) / 2;
  secs = frames / fps;
  sprintf(buf, "%02d:%02d", secs / 60, secs % 60);
}

void validatechnview(void)
{
  int group = VISIBLECHANNELS;
  if (numchannels <= VISIBLECHANNELS)
  {
    chnview = 0;
  }
  else
  {
    if (editorInfo.epchn < chnview) chnview = (editorInfo.epchn / group) * group;
    if (editorInfo.epchn >= chnview + group) chnview = (editorInfo.epchn / group) * group;
    if (chnview > numchannels - group) chnview = numchannels - group;
    if (chnview < 0) chnview = 0;
  }
  if (numchannels <= VISIBLEORDERCHNS)
    ordchnview = 0;
  else
  {
    // follow the orderlist cursor only when it moves (the mouse wheel may scroll the voices freely)
    static int lasteschn = -1;
    if (editorInfo.eschn != lasteschn)
    {
      if (editorInfo.eschn < ordchnview) ordchnview = editorInfo.eschn;
      if (editorInfo.eschn >= ordchnview + VISIBLEORDERCHNS) ordchnview = editorInfo.eschn - VISIBLEORDERCHNS + 1;
      lasteschn = editorInfo.eschn;
    }
    if (ordchnview > numchannels - VISIBLEORDERCHNS) ordchnview = numchannels - VISIBLEORDERCHNS;
    if (ordchnview < 0) ordchnview = 0;
  }
}

// Draws the main screen into the screen buffer only. The caller shows it
// (fliptoscreen): a dialog draws itself on top first - presenting the main
// screen alone here made every dialog flicker (each frame without and with
// the dialog, very visible with the vsync of macOS)
void printmainscreen(void)
{
  clearscreen();
  printstatus();
  forceredraw();
}

static void drawtooltip(void);

void displayupdate(void)
{
  if (cursorflashdelay >= 6)
  {
    cursorflashdelay %= 6;
    cursorflash++;
    cursorflash &= 3;
  }
  printstatus();
  drawtooltip();   // only on the main screen, not behind dialogs
  tip_mainscreen = 1;
  tip_context[0] = 0;
  fliptoscreen();
}

// ---------------------------------------------------------------------------
// Toolbar
// ---------------------------------------------------------------------------

int digicursample = 1;

int theme_isamiga(void)
{
  return !strcmp(theme_name(theme), "Amiga");
}

static void drawtoolbar(void)
{
  int x;
  char buf[80];
  int hc = MKCOL(C_HEADERTEXT, C_PANEL);

  printblankc(0, TOOLBAR_Y, hc, MAX_COLUMNS);
  drawimage(0, TOOLBAR_Y, "logo", 2, 1);
  printtext(3, TOOLBAR_Y, MKCOL(15, C_PANEL), "DigiGoat");
  printtext(12, TOOLBAR_Y, MKCOL(3, C_PANEL), PROGRAMVERSION);

  x = 18;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_NEWDOC " New ", BTN_NEW, 0, 0); x += 8;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_FOLDER " Open ", BTN_OPEN, 0, 0); x += 9;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_DISK " Save ", BTN_SAVE, 0, 0); x += 9;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_LOADINS " Ins ", BTN_INSLOAD, 0, 0); x += 8;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_SAVEINS " Ins ", BTN_INSSAVE, 0, 0); x += 8;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_WAVE " Samples ", BTN_SMPEDIT, 0, 0); x += 12;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_CHIP " SID ", BTN_EXPORTSID, 0, 0); x += 8;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_PRG " PRG ", BTN_EXPORTPRG, 0, 0); x += 8;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_WAVE " Audio ", BTN_EXPORTAUDIO, 0, 0); x += 10;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_FILM " Video ", BTN_EXPORTVIDEO, 0, 0); x += 10;

  // the colour scheme: a menu with a live preview
  snprintf(buf, sizeof buf, " %s " GS_DOWN " ", theme_name(theme));
  x = MAX_COLUMNS - 18 - (int)strlen(buf);
  ui_drawbutton(x, TOOLBAR_Y, buf, BTN_THEME, 0, 1);
  x = MAX_COLUMNS - 17;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_HELP " Help ", BTN_HELP, 0, 0); x += 9;
  ui_drawbutton(x, TOOLBAR_Y, " " GS_INFO " Info ", BTN_INFO, 0, 0);
}

static void drawsettingsbar(void)
{
  int x = 0;
  int pc = MKCOL(7, C_PANEL);
  char buf[80];

  printblankc(0, SETTINGS_Y, pc, MAX_COLUMNS);
  x = 1;
  ui_drawbutton(x, SETTINGS_Y, " " GS_PLAY " Play ", BTN_PLAY, 0, isplaying() && lastsonginit == PLAY_BEGINNING); x += 9;
  ui_drawbutton(x, SETTINGS_Y, " " GS_PLAYPOS " Pos ", BTN_PLAYPOS, 0, isplaying() && lastsonginit == PLAY_POS); x += 8;
  ui_drawbutton(x, SETTINGS_Y, " " GS_PLAYPAT " Patt ", BTN_PLAYPATT, 0, isplaying() && lastsonginit == PLAY_PATTERN); x += 9;
  ui_drawbutton(x, SETTINGS_Y, " " GS_STOP " Stop ", BTN_STOP, 0, 0); x += 9;
  ui_drawbutton(x, SETTINGS_Y, " Follow ", BTN_FOLLOW, 0, followplay); x += 10;

  {
    const char *mn = " SID 6581 ";
    ui_drawbutton(x, SETTINGS_Y, mn, BTN_MODEL, 0, 0); x += strlen(mn) + 1;
  }
  {
    static char rb[24];
    sprintf(rb, " Digi: %s ", digi_fullrange() ? "Full" : "Clean");
    ui_drawbutton(x, SETTINGS_Y, rb, BTN_DIGIDEPTH, 0, !digi_fullrange());
    x += strlen(rb) + 1;
  }
  ui_drawbutton(x, SETTINGS_Y, editorInfo.ntsc ? " NTSC " : " PAL ", BTN_NTSC, 0, 0); x += editorInfo.ntsc ? 7 : 6;
  if (editorInfo.multiplier)
    sprintf(buf, " " GS_PREV "%2dx" GS_NEXT " ", editorInfo.multiplier);
  else
    sprintf(buf, " " GS_PREV "25Hz" GS_NEXT " ");
  ui_drawbutton(x, SETTINGS_Y, buf, BTN_SPEED, 0, 0); x += strlen(buf) + 1;
  sprintf(buf, " HR %04X ", editorInfo.adparam);
  ui_drawbutton(x, SETTINGS_Y, buf, BTN_HR, 0, eamode);
  if (eamode) printcursor(x + 4 + editorInfo.eacolumn, SETTINGS_Y, 1);
  x += 10;
  ui_drawbutton(x, SETTINGS_Y, " FV ", BTN_FV, 0, editorInfo.finevibrato); x += 5;
  ui_drawbutton(x, SETTINGS_Y, " PO ", BTN_PO, 0, editorInfo.optimizepulse); x += 5;
  ui_drawbutton(x, SETTINGS_Y, " RO ", BTN_RO, 0, editorInfo.optimizerealtime); x += 5;
  ui_drawbutton(x, SETTINGS_Y, " INT ", BTN_INT, 0, interpolate & 1); x += 6;
  ui_drawbutton(x, SETTINGS_Y, " FP ", BTN_FP, 0, (interpolate & 2) ? 1 : 0); x += 5;
}

// ---------------------------------------------------------------------------
// Pattern editor: 4 tracks with vertical VU bars
// ---------------------------------------------------------------------------

static int chnlevel(int c)
{
  int env;
  if (chn[c].mute) return 0;
  if (c == DIGI_CHN)
  {
    float buf[512];
    int i;
    float peak = 0;
    sid_getlivescope(3, buf, 512);
    for (i = 0; i < 512; i++)
      if (fabsf(buf[i]) > peak) peak = fabsf(buf[i]);
    return digi_active() ? (int)(peak * 255) : 0;
  }
  // 8580 boost: voice 3 only holds the digi level while a sample plays
  if ((c == 2) && (digi_boosted())) return 0;
  env = sid_getenv(0, c % 3);
  if (!(sidreg[0][4 + 7 * (c % 3)] & 0xf0)) env = env / 2;
  return env;
}

// smoothed levels (fast attack, slow decay like the ProTracker bars)
static float vulevel[4];

static void drawvu(int ch, int x, int bg)
{
  int lv = chnlevel(ch);
  int rows = VISIBLEPATTROWS;
  int eighths, r;
  if (lv > vulevel[ch]) vulevel[ch] = lv;
  else vulevel[ch] = vulevel[ch] * 0.85f;
  eighths = (int)(vulevel[ch] * rows * 8 / 255);
  for (r = 0; r < rows; r++)
  {
    int y = PATT_ROWS_Y + rows - 1 - r;
    int v = eighths - r * 8;
    int col = r < rows / 2 ? C_RB4 : (r < rows * 5 / 6 ? C_RB3 : C_RB1);
    int i;
    for (i = 0; i < 3; i++)
    {
      if (v <= 0) printglyph(x + i, y, MKCOL(C_LINE, bg), r == 0 ? GL_BAR1 : ' ');
      else printglyph(x + i, y, MKCOL(col, bg), v >= 8 ? GL_FULL : GL_BAR1 + v - 1);
    }
  }
}

static void drawpatterns(void)
{
  int c, d, i;
  char buf[80];
  int amiga = theme_isamiga();
  int pbg = amiga ? 0 : C_PANEL;
  int hcol = MKCOL(C_HEADERTEXT, editorInfo.editmode == EDIT_PATTERN ? C_SELECT : C_HEADER);

  validatechnview();
  chnview = 0;

  // Panel header with the generators
  printblankc(PATT_X, PATT_Y, hcol, PATT_W);
  printtext(PATT_X + 1, PATT_Y, hcol, "PATTERNS");
  sprintf(buf, "3 SID voices + digi track   rows %d", pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]);
  printtext(PATT_X + 11, PATT_Y, hcol, buf);
  {
    int x = PATT_X + PATT_W - 46;
    ui_drawbutton(x, PATT_Y, " Compose ", BTN_COMPOSE, 0, 0); x += 10;
    ui_drawbutton(x, PATT_Y, " Bass ", BTN_BASS, 0, 0); x += 7;
    ui_drawbutton(x, PATT_Y, " Beat ", BTN_BEAT, 0, 0); x += 7;
    ui_drawbutton(x, PATT_Y, " Improve ", BTN_IMPROVE, 0, 0); x += 10;
    ui_drawbutton(x, PATT_Y, " Orderlist ", BTN_ORDEDIT, 0, 0);
  }

  // Tool row: transpose, mark, select pattern, cut / copy / paste
  {
    int lc = MKCOL(7, C_PANEL);
    int x = PATT_X + 2;
    printblankc(PATT_X, PATT_TOOLS_Y, lc, PATT_W);
    ui_drawbutton(x, PATT_TOOLS_Y, " -1 ", BTN_TRANSDN, 0, 0); x += 5;
    ui_drawbutton(x, PATT_TOOLS_Y, " +1 ", BTN_TRANSUP, 0, 0); x += 5;
    ui_drawbutton(x, PATT_TOOLS_Y, " -12 ", BTN_OCTDN, 0, 0); x += 6;
    ui_drawbutton(x, PATT_TOOLS_Y, " +12 ", BTN_OCTUP, 0, 0); x += 6;
    ui_drawbutton(x, PATT_TOOLS_Y, " " GS_UP " ", BTN_MARKUP, 0, 0); x += 4;
    ui_drawbutton(x, PATT_TOOLS_Y, " " GS_DOWN " ", BTN_MARKDN, 0, 0); x += 4;
    ui_drawbutton(x, PATT_TOOLS_Y, " All ", BTN_MARKALL, 0, editorInfo.epmarkchn != -1); x += 6;
    ui_drawbutton(x, PATT_TOOLS_Y, " " GS_PREV " ", BTN_PATTPREV, 0, 0); x += 4;
    ui_drawbutton(x, PATT_TOOLS_Y, " " GS_NEXT " ", BTN_PATTNEXT, 0, 0); x += 4;
    ui_drawbutton(x, PATT_TOOLS_Y, " Cut ", BTN_CUT, 0, 0); x += 6;
    ui_drawbutton(x, PATT_TOOLS_Y, " Copy ", BTN_COPY, 0, 0); x += 7;
    ui_drawbutton(x, PATT_TOOLS_Y, " Paste ", BTN_PASTE, 0, 0); x += 9;
    printtext(x, PATT_TOOLS_Y, lc, "DIGI track: digi instrument = sample, note = rate, === stops");
  }

  // Background of the pattern area
  fillarea(PATT_X, PATT_CHNHDR_Y, PATT_W, VISIBLEPATTROWS + 1, MKCOL(8, pbg), ' ');

  if ((followplay) && (isplaying()))
  {
    Uint32 now = SDL_GetTicks();
    int holdpatt = (int)(follow_pattuntil - now) > 0, holdord = (int)(follow_orduntil - now) > 0;
    for (c = 0; c < numchannels; c++)
    {
      int newpos = chn[c].pattptr / 4;
      if (holdpatt) goto ORDERLIST;
      if (chn[c].advance) editorUndoInfo.editorInfo[c].epnum = chn[c].pattnum;

      if (newpos > pattlen[editorUndoInfo.editorInfo[c].epnum]) newpos = pattlen[editorUndoInfo.editorInfo[c].epnum];

      if (c == editorInfo.epchn)
      {
        editorInfo.eppos = newpos;
        editorInfo.epview = newpos-VISIBLEPATTROWS/2;
      }

    ORDERLIST:
      if (holdord) continue;
      newpos = chn[c].songptr;
      newpos--;
      if (newpos < 0) newpos = 0;
      if (newpos > songlen[editorInfo.esnum][c]) newpos = songlen[editorInfo.esnum][c];

      if ((c == editorInfo.eschn) && (chn[c].advance))
      {
        editorInfo.eseditpos = newpos;
        if (newpos - editorInfo.esview < 0)
          editorInfo.esview = newpos;
        if (newpos - editorInfo.esview >= VISIBLEORDERLIST)
          editorInfo.esview = newpos - VISIBLEORDERLIST + 1;
      }
    }
  }

  for (i = 0; i < VISIBLECHANNELS; i++)
  {
    int x = CHN_X(i);
    int box = CHN_BOX(i);
    int ch = i;
    int pn;
    int sel = (ch == editorInfo.epchn);
    int hdrbg = sel ? C_SELECT : C_HEADER;
    if (ch >= numchannels) break;
    pn = editorUndoInfo.editorInfo[ch].epnum;

    // Track header
    printblankc(box, PATT_CHNHDR_Y, MKCOL(C_HEADERTEXT, hdrbg), CHN_W - 1);
    if (ch == DIGI_CHN) strcpy(buf, " DIGI ");
    else sprintf(buf, " SID %d ", ch + 1);
    printtext(box + 1, PATT_CHNHDR_Y, MKCOL(chn[ch].mute ? CMUTE : C_HEADERTEXT, hdrbg), buf);
    sprintf(buf, "Patt %02X", pn);
    printtext(box + 10, PATT_CHNHDR_Y, MKCOL(C_HEADERTEXT, hdrbg), buf);
    ui_addbutton(box + 15, PATT_CHNHDR_Y, 2, BTN_PATTNUM, ch);
    if (ch == DIGI_CHN)
    {
      int sm = digi_playingsample();
      if (sm) sprintf(buf, "%02X %-8.8s", sm, digisample[sm].name);
      else strcpy(buf, "");
      printtext(box + 18, PATT_CHNHDR_Y, MKCOL(C_RB3, hdrbg), buf);
    }
    else
    {
      static const char *wn[8] = {"", "tri", "saw", "t+s", "pul", "p+t", "p+s", "pts"};
      int w = sidreg[0][4 + 7 * ch];
      if (w & 0x80) strcpy(buf, "noise");
      else strcpy(buf, wn[(w >> 4) & 7]);
      printtext(box + 18, PATT_CHNHDR_Y, MKCOL(C_RB3, hdrbg), buf);
    }
    printtext(box + CHN_W - 5, PATT_CHNHDR_Y, chn[ch].mute ? MKCOL(C_HEADERTEXT, 4) : MKCOL(C_HEADERTEXT, hdrbg), "M");
    ui_addbutton(box + CHN_W - 5, PATT_CHNHDR_Y, 1, BTN_MUTE, ch);
    {
      int solo = !chn[ch].mute;
      for (c = 0; c < numchannels; c++)
        if ((c != ch) && (!chn[c].mute)) solo = 0;
      printtext(box + CHN_W - 3, PATT_CHNHDR_Y, solo ? MKCOL(C_HEADERTEXT, 10) : MKCOL(C_HEADERTEXT, hdrbg), "S");
    }
    ui_addbutton(box + CHN_W - 3, PATT_CHNHDR_Y, 1, BTN_SOLO, ch);

    // separator between the tracks
    for (d = 0; d < VISIBLEPATTROWS; d++)
      printglyph(box + CHN_W - 1, PATT_ROWS_Y + d, MKCOL(C_LINE, pbg), GL_VLINE);

    drawvu(ch, CHN_VU_X(i), pbg);

    for (d = 0; d < VISIBLEPATTROWS; d++)
    {
      int p = editorInfo.epview + d;
      int y = PATT_ROWS_Y + d;
      int rowbg = pbg;
      int playing = 0;
      int muted = chn[ch].mute;
      int beat = (p >= 0) && ((p % stepsize) == 0);
      unsigned char *pp;

      if ((p < 0) || (p > pattlen[pn]))
        continue;

      if ((pn == chn[ch].pattnum) && (isplaying()))
      {
        int chnrow = chn[ch].pattptr / 4;
        if (chnrow > pattlen[chn[ch].pattnum]) chnrow = pattlen[chn[ch].pattnum];
        if (chnrow == p) playing = 1;
      }

      if ((beat) && (!amiga)) rowbg = C_BEATROW;
      if (p == editorInfo.eppos) rowbg = C_EDITROW;
      if (playing) rowbg = C_PLAYROW;

      printblankc(box + 6, y, MKCOL(8, rowbg), CHN_W - 7);

      if (!(patterndispmode & 1))
      {
        if (p < 100) sprintf(buf, " %02d", p);
        else sprintf(buf, "%03d", p);
      }
      else
        sprintf(buf, " %02X", p);
      if (amiga) printtext(x - 1, y, MKCOL(beat ? 11 : 9, rowbg), buf);
      else printtext(x - 1, y, MKCOL(beat ? 7 : 3, rowbg), buf);

      pp = &pattern[pn][p*4];
      if (pp[0] == ENDPATT)
      {
        printtext(x + 3, y, MKCOL(muted ? CMUTE : 7, rowbg), "-- END --");
      }
      else
      {
        int note = pp[0];
        int notecol = 15;
        if (note == REST) notecol = 3;
        else if ((note == KEYOFF) || (note == KEYON)) notecol = 6;
        if (muted) notecol = CMUTE;
        printtext(x + 3, y, MKCOL(notecol, rowbg), notename[note - FIRSTNOTE]);

        if ((!pp[1]) && (patterndispmode & 2))
          printtext(x + 7, y, MKCOL(3, rowbg), "..");
        else
        {
          sprintf(buf, "%02X", pp[1]);
          printtext(x + 7, y, MKCOL(muted ? CMUTE : (pp[1] ? 11 : 3), rowbg), buf);
        }
        if ((!pp[2]) && (patterndispmode & 2))
          printtext(x + 9, y, MKCOL(3, rowbg), "...");
        else
        {
          sprintf(buf, "%01X", pp[2]);
          printtext(x + 9, y, MKCOL(muted ? CMUTE : (pp[2] ? 14 : 3), rowbg), buf);
          sprintf(buf, "%02X", pp[3]);
          printtext(x + 10, y, MKCOL(muted ? CMUTE : (pp[2] ? 14 : 3), rowbg), buf);
        }
        // the sample name of digi notes
        if ((ch == DIGI_CHN) && (pp[1]) && (digi_isinstrument(pp[1])) && (note != REST))
        {
          int sm = digi_instrsample(pp[1]);
          if ((sm) && (digisample[sm].length))
          {
            sprintf(buf, "%.9s", digisample[sm].name);
            printtext(x + 13, y, MKCOL(muted ? CMUTE : 3, rowbg), buf);
          }
        }
        // an ordinary instrument on the DIGI track plays nothing: show it red
        else if ((ch == DIGI_CHN) && (pp[1]) && (note < REST))
        {
          sprintf(buf, "%02X", pp[1]);
          printtext(x + 7, y, MKCOL(muted ? CMUTE : 10, rowbg), buf);
          printtext(x + 13, y, MKCOL(muted ? CMUTE : 10, rowbg), "no digi!");
        }
      }

      // Marked area
      if (ch == editorInfo.epmarkchn)
      {
        int lo = editorInfo.epmarkstart < editorInfo.epmarkend ? editorInfo.epmarkstart : editorInfo.epmarkend;
        int hi = editorInfo.epmarkstart < editorInfo.epmarkend ? editorInfo.epmarkend : editorInfo.epmarkstart;
        if ((p >= lo) && (p <= hi))
          printbgx(x + 3, y, C_SELECT, 9);
      }

      // Cursor
      if ((p == editorInfo.eppos) && (editorInfo.editmode == EDIT_PATTERN) && (editorInfo.epchn == ch) && (!eamode))
      {
        switch (editorInfo.epcolumn)
        {
          case 0:
          printcursor(x + 3, y, 3);
          break;

          default:
          printcursor(x + 6 + editorInfo.epcolumn, y, 1);
          break;
        }
      }
    }
  }
}

// ---------------------------------------------------------------------------
// Upper block: orderlist, song info, memory, instrument, tables, scope, sample
// ---------------------------------------------------------------------------

static void panelheaderx(int x, int w, int y, const char *title, int active)
{
  int col = MKCOL(C_HEADERTEXT, active ? C_SELECT : C_HEADER);
  printblankc(x, y, col, w);
  printtext(x + 1, y, col, title);
}

static const char *trackname(int c)
{
  static const char *n[4] = {"SID1", "SID2", "SID3", "DIGI"};
  return (c >= 0) && (c < 4) ? n[c] : "?";
}

static void draworderlist(void)
{
  int c, d;
  char buf[80];
  int active = editorInfo.editmode == EDIT_ORDERLIST;
  int hc = MKCOL(C_HEADERTEXT, active ? C_SELECT : C_HEADER);

  panelheaderx(ORD_PANEL_X, ORD_PANEL_W, ORD_Y, "ORDERLIST", active);
  sprintf(buf, "SUB " GS_PREV "%02X" GS_NEXT, editorInfo.esnum);
  printtext(ORD_PANEL_X + 11, ORD_Y, hc, buf);
  ui_addbutton(ORD_PANEL_X + 15, ORD_Y, 4, BTN_SUBTUNE, 0);
  sprintf(buf, "POS %02X", editorInfo.eseditpos);
  printtext(ORD_PANEL_X + 21, ORD_Y, hc, buf);
  ui_drawbutton(ORD_PANEL_X + ORD_PANEL_W - 7, ORD_Y, " Edit ", BTN_ORDEDIT, 0, 0);
  ui_drawbutton(ORD_PANEL_X + ORD_PANEL_W - 14, ORD_Y, ordview ? " " GS_HLINE GS_HLINE " " : " " GS_VLINE GS_VLINE " ", BTN_ORDLAYOUT, 0, 0);

  if (ordview)
  {
    // the view of the orderlist editor: positions as rows (view only)
    extern void orderlist_drawvertical(int x0, int y0, int w, int rows);
    orderlist_drawvertical(ORD_PANEL_X, ORD_ROWS_Y, ORD_PANEL_W, VISIBLEORDERCHNS);
    return;
  }

  fillarea(ORD_PANEL_X, ORD_ROWS_Y, ORD_PANEL_W, VISIBLEORDERCHNS, MKCOL(8, C_PANEL), ' ');

  for (int vc = 0; vc < numchannels && vc < VISIBLEORDERCHNS; vc++)
  {
    int y = ORD_ROWS_Y + vc;
    c = vc + ordchnview;
    if (c >= numchannels) break;
    printtext(ORD_PANEL_X + 1, y, MKCOL(c == editorInfo.eschn ? 15 : 7, C_PANEL), trackname(c));

    for (d = 0; d < VISIBLEORDERLIST; d++)
    {
      int p = editorInfo.esview+d;
      int color = 8;
      int bg = C_PANEL;
      if (isplaying())
      {
        int chnpos = chn[c].songptr;
        chnpos--;
        if (chnpos < 0) chnpos = 0;
        if ((p == chnpos) && (chn[c].advance)) bg = C_PLAYROW;
      }
      // the position whose pattern is shown in the pattern editor: highlighted
      if (p == editorUndoInfo.editorInfo[c].espos)
      {
        color = CEDIT;
        if (bg != C_PLAYROW) bg = C_SELECTPOS;
      }
      if ((editorUndoInfo.editorInfo[c].esend) && (p == editorUndoInfo.editorInfo[c].esend)) color = CEDIT;

      if ((p < 0) || (p > (songlen[editorInfo.esnum][c]+1)) || (p > MAX_SONGLEN+1))
      {
        sprintf(buf, "   ");
      }
      else
      {
        unsigned char v = songorder[editorInfo.esnum][c][p];
        if (v < LOOPSONG)
        {
          if ((v < REPEAT) || (p >= songlen[editorInfo.esnum][c]))
          {
            sprintf(buf, "%02X ", v);
            if ((p >= songlen[editorInfo.esnum][c]) && (color == 8)) color = 6;
          }
          else
          {
            if (v >= TRANSUP)
            {
              sprintf(buf, "+%01X ", v&0xf);
              if (color == 8) color = 14;
            }
            else
            {
              if (v >= TRANSDOWN)
              {
                sprintf(buf, "-%01X ", 16-(v & 0x0f));
                if (color == 8) color = 14;
              }
              else
              {
                sprintf(buf, "R%01X ", (v+1) & 0x0f);
                if (color == 8) color = 13;
              }
            }
          }
        }
        if (v == LOOPSONG)
        {
          sprintf(buf, "RST");
          if (color == 8) color = 6;
        }
      }
      if ((bg == C_PLAYROW) && (color == 8)) color = 15;
      if ((bg == C_SELECTPOS) && (color == CEDIT)) color = 15;
      printtext(ORD_X + d*3, y, MKCOL(color, bg), buf);
      if (c == editorInfo.esmarkchn)
      {
        int lo = editorInfo.esmarkstart < editorInfo.esmarkend ? editorInfo.esmarkstart : editorInfo.esmarkend;
        int hi = editorInfo.esmarkstart < editorInfo.esmarkend ? editorInfo.esmarkend : editorInfo.esmarkstart;
        if ((p >= lo) && (p <= hi))
          printbgx(ORD_X + d*3, y, C_SELECT, p != hi ? 3 : 2);
      }
      if ((p == editorInfo.eseditpos) && (editorInfo.editmode == EDIT_ORDERLIST) && (editorInfo.eschn == c) && (!eamode))
        printcursor(ORD_X + d*3 + editorInfo.escolumn, y, 1);
    }
  }
}

static void drawinstrument(void)
{
  char buf[80];
  int active = (editorInfo.editmode == EDIT_INSTRUMENT);
  int hc = MKCOL(C_HEADERTEXT, active ? C_SELECT : C_HEADER);
  int c;
  int isdigi = digi_isinstrument(editorInfo.einum);
  static const char *names[9] = {"Attack/Decay", "Sustain/Release", "Wavetable Pos", "Pulsetable Pos",
    "Filtertable Pos", "Vibrato Param", "Vibrato Delay", "HR/Gate Timer", "1stFrame Wave"};
  int vals[9];

  panelheaderx(INS_PANEL_X, INS_PANEL_W, INS_Y, isdigi ? "DIGI INS" : "INSTRUMENT", active);
  sprintf(buf, GS_PREV "%02X" GS_NEXT, editorInfo.einum);
  printtext(INS_PANEL_X + 12, INS_Y, hc, buf);
  ui_addbutton(INS_PANEL_X + 12, INS_Y, 4, BTN_INSTRNUM, 0);
  sprintf(buf, "%-15s", instr[editorInfo.einum].name);
  printtext(INS_NAME_X, INS_Y, MKCOL(C_RB3, active ? C_SELECT : C_HEADER), buf);
  ui_drawbutton(INS_PANEL_X + INS_PANEL_W - 13, INS_Y, " " GS_DICE GS_DICER " ", BTN_RANDOMINS, 0, 0);
  ui_drawbutton(INS_PANEL_X + INS_PANEL_W - 9, INS_Y, " Library ", BTN_LIBRARY, 0, 0);

  fillarea(INS_PANEL_X, INS_ROWS_Y, INS_PANEL_W, 5, MKCOL(8, C_PANEL), ' ');
  vals[0] = instr[editorInfo.einum].ad;
  vals[1] = instr[editorInfo.einum].sr;
  vals[2] = instr[editorInfo.einum].ptr[WTBL];
  vals[3] = instr[editorInfo.einum].ptr[PTBL];
  vals[4] = instr[editorInfo.einum].ptr[FTBL];
  vals[5] = instr[editorInfo.einum].ptr[STBL];
  vals[6] = instr[editorInfo.einum].vibdelay;
  vals[7] = instr[editorInfo.einum].gatetimer;
  vals[8] = instr[editorInfo.einum].firstwave;
  for (c = 0; c < 9; c++)
  {
    int x = c < 5 ? INS_COL1_X : INS_COL2_X;
    int y = INS_ROWS_Y + (c % 5);
    int sel = (editorInfo.eipos == c);
    const char *nm = names[c];
    if ((isdigi) && (c == 0)) nm = "Digi Sample";
    printtext(x, y, MKCOL(sel ? CEDIT : 7, C_PANEL), nm);
    sprintf(buf, "%02X", vals[c]);
    printtext(x + INS_VAL_OFS, y, MKCOL(sel ? CEDIT : 15, C_PANEL), buf);
  }

  fillarea(INS_PANEL_X, ADSR_Y, INS_PANEL_W, 3, MKCOL(8, C_PANEL), ' ');
  if (isdigi)
  {
    // a digi instrument: the sample instead of the ADSR graph
    int sm = digi_instrsample(editorInfo.einum);
    if ((sm) && (digisample[sm].length))
    {
      DIGISAMPLE *ds = &digisample[sm];
      sprintf(buf, "Sample %02X  %-22.22s", sm, ds->name);
      printtext(INS_PANEL_X + 1, ADSR_Y, MKCOL(15, C_PANEL), buf);
      sprintf(buf, "%5d Hz at %s, %d samples, %s", ds->rate, notename[ds->basenote], ds->length, ds->loop ? "loop" : "one shot");
      printtext(INS_PANEL_X + 1, ADSR_Y + 1, MKCOL(7, C_PANEL), buf);
      {
        // the SID voices this instrument silences while its sample plays
        int m = digi_instrmute(editorInfo.einum), v;
        printtext(INS_PANEL_X + 1, ADSR_Y + 2, MKCOL(7, C_PANEL), "Mute SID:");
        for (v = 0; v < 3; v++)
        {
          int boosted = (v == 2) && (digimode == DIGIMODE_BOOST);
          sprintf(buf, "[%c%d]", (m >> v) & 1 ? 'x' : ' ', v + 1);
          printtext(INS_PANEL_X + 11 + v * 5, ADSR_Y + 2, MKCOL(boosted ? 11 : ((m >> v) & 1 ? CEDIT : 15), C_PANEL), buf);
          ui_addbutton(INS_PANEL_X + 11 + v * 5, ADSR_Y + 2, 4, BTN_DIGIMUTE, v);
        }
        printtext(INS_PANEL_X + 27, ADSR_Y + 2, MKCOL(11, C_PANEL), "keyoff stops");
      }
    }
    else
    {
      sprintf(buf, "Sample %02X is empty - load one in the sample panel", vals[0]);
      printtext(INS_PANEL_X + 1, ADSR_Y, MKCOL(4, C_PANEL), buf);
    }
    ui_addbutton(INS_PANEL_X, ADSR_Y, INS_PANEL_W, BTN_SMPEDIT, 0);
    ui_addbutton(INS_PANEL_X, ADSR_Y + 1, INS_PANEL_W, BTN_SMPEDIT, 0);
  }
  else
  {
    int ad = instr[editorInfo.einum].ad, sr = instr[editorInfo.einum].sr;
    char t[16];
    int tx = INS_PANEL_X + ADSR_W + 2;
    drawadsrgraph(0, INS_PANEL_X + 1, ADSR_Y, ADSR_W, 3, ad, sr, MKCOL(11, C_PANEL));
    adsr_timestr(t, adsr_attackms(ad >> 4));
    sprintf(buf, "A %8s", t);
    printtext(tx, ADSR_Y, MKCOL(7, C_PANEL), buf);
    adsr_timestr(t, adsr_decayms(ad & 15));
    sprintf(buf, "D %8s", t);
    printtext(tx, ADSR_Y + 1, MKCOL(7, C_PANEL), buf);
    adsr_timestr(t, adsr_decayms(sr & 15));
    sprintf(buf, "S%X R%7s", sr >> 4, t);
    printtext(tx, ADSR_Y + 2, MKCOL(7, C_PANEL), buf);
    ui_addbutton(INS_PANEL_X, ADSR_Y, INS_PANEL_W, BTN_ADSRGRAPH, 0);
  }

  if ((editorInfo.editmode == EDIT_INSTRUMENT) && (!eamode))
  {
    if (editorInfo.eipos < 9)
      printcursor((editorInfo.eipos < 5 ? INS_COL1_X : INS_COL2_X) + INS_VAL_OFS + editorInfo.eicolumn, INS_ROWS_Y + (editorInfo.eipos % 5), 1);
    else
      printcursor(INS_NAME_X + editstring_cursor(instr[editorInfo.einum].name), INS_Y, 1);
  }
}

static void drawtables(void)
{
  int c, d;
  char buf[80];
  int active = (editorInfo.editmode == EDIT_TABLES);
  static const char *tnames[4] = {"WAVE", "PULSE", "FILTER", "SPEED"};

  panelheaderx(TBL_PANEL_X, TBL_PANEL_W, TBL_Y, "", active);
  for (c = 0; c < MAX_TABLES; c++)
    printtext(TBL_X(c), TBL_Y, MKCOL(C_HEADERTEXT, active ? C_SELECT : C_HEADER), tnames[c]);
  fillarea(TBL_PANEL_X, TBL_ROWS_Y, TBL_PANEL_W, VISIBLETABLEROWS, MKCOL(8, C_PANEL), ' ');

  for (c = 0; c < MAX_TABLES; c++)
  {
    for (d = 0; d < VISIBLETABLEROWS; d++)
    {
      int p = editorInfo.etview[c]+d;
      int color = 8;
      int bg = (p & 1) ? C_PANEL : C_BEATROW;

      if (p >= MAX_TABLELEN) continue;
      switch (c)
      {
        case WTBL:
        if (ltable[c][p] >= WAVECMD) color = 14;
        break;

        case PTBL:
        if (ltable[c][p] >= 0x80) color = 14;
        break;

        case FTBL:
        if ((ltable[c][p] >= 0x80) || ((!ltable[c][p]) && (rtable[c][p]))) color = 14;
        break;
      }
      if (ltable[c][p] == 0xff) color = 13;
      if ((!ltable[c][p]) && (!rtable[c][p])) color = 3;
      if ((p == editorInfo.etpos) && (editorInfo.etnum == c)) color = CEDIT;
      sprintf(buf, "%02X", p+1);
      printtext(TBL_X(c), TBL_ROWS_Y + d, MKCOL(3, bg), buf);
      sprintf(buf, "%02X %02X", ltable[c][p], rtable[c][p]);
      printtext(TBL_X(c) + 3, TBL_ROWS_Y + d, MKCOL(color, bg), buf);

      if (editorInfo.etmarknum == c)
      {
        int lo = editorInfo.etmarkstart < editorInfo.etmarkend ? editorInfo.etmarkstart : editorInfo.etmarkend;
        int hi = editorInfo.etmarkstart < editorInfo.etmarkend ? editorInfo.etmarkend : editorInfo.etmarkstart;
        if ((p >= lo) && (p <= hi))
          printbgx(TBL_X(c) + 3, TBL_ROWS_Y + d, C_SELECT, 5);
      }
    }
  }

  if ((editorInfo.editmode == EDIT_TABLES) && (!eamode))
    printcursor(TBL_X(editorInfo.etnum) + 3 + (editorInfo.etcolumn & 1) + (editorInfo.etcolumn/2)*3, TBL_ROWS_Y + editorInfo.etpos - editorInfo.etview[editorInfo.etnum], 1);
}

static void drawnames(void)
{
  char buf[80];
  int active = (editorInfo.editmode == EDIT_NAMES);
  int c;
  static const char *labels[3] = {"Name", "Author", "Released"};
  char *values[3];

  values[0] = songname;
  values[1] = authorname;
  values[2] = copyrightname;

  panelheaderx(NAMES_PANEL_X, NAMES_PANEL_W, NAMES_Y, "SONG INFO", active);
  fillarea(NAMES_PANEL_X, NAMES_ROWS_Y, NAMES_PANEL_W, 3, MKCOL(8, C_PANEL), ' ');
  for (c = 0; c < 3; c++)
  {
    printtext(NAMES_X, NAMES_ROWS_Y + c, MKCOL(7, C_PANEL), labels[c]);
    sprintf(buf, "%-32s", values[c]);
    printtext(NAMES_VAL_X, NAMES_ROWS_Y + c, MKCOL(15, C_BEATROW), buf);
  }
  if ((editorInfo.editmode == EDIT_NAMES) && (!eamode))
    printcursor(NAMES_VAL_X + editstring_cursor(values[editorInfo.enpos]), NAMES_ROWS_Y + editorInfo.enpos, 1);
}

// Digi memory and the sample slots
static void drawmemory(void)
{
  char buf[100];
  int total = digi_totalbytes();
  int budget = 40000;   // free RAM for samples next to player and song ($1000-$CFFF)
  int c, w = COLA_W - 14;
  int filled = total * w / budget;
  int y;

  panelheaderx(COLA_X, COLA_W, MEM_Y, "DIGI SAMPLES", 0);
  fillarea(COLA_X, MEM_ROWS_Y, COLA_W, UPPER_END_Y - MEM_ROWS_Y + 1, MKCOL(8, C_PANEL), ' ');
  sprintf(buf, "Memory %5d", total);
  printtext(COLA_X + 1, MEM_ROWS_Y, MKCOL(7, C_PANEL), buf);
  if (filled > w) filled = w;
  for (c = 0; c < w; c++)
    printglyph(COLA_X + 13 + c, MEM_ROWS_Y, MKCOL(c < filled ? (filled > w * 9 / 10 ? C_RB1 : C_RB4) : C_LINE, C_PANEL), c < filled ? GL_FULL : GL_BAR1);
  // the sample slots: 2 columns of names
  y = MEM_ROWS_Y + 1;
  for (c = 1; c < MAX_DIGI; c++)
  {
    int col = (c - 1) / 7, row = (c - 1) % 7;
    int x = COLA_X + 1 + col * 9;
    int cc;
    if (col > 4) break;
    if (y + row > UPPER_END_Y) continue;
    if (digisample[c].length) sprintf(buf, "%02X %-5.5s", c, digisample[c].name);
    else sprintf(buf, "%02X -    ", c);
    cc = digisample[c].length ? 8 : 3;
    if (c == digi_playingsample()) cc = C_RB4;
    printtext(x, y + row, MKCOL(c == digicursample ? 15 : cc, c == digicursample ? C_SELECT : C_PANEL), buf);
    ui_addbutton(x, y + row, 8, BTN_SMPNUM, c);
  }
}

// one oscilloscope into the RGB canvas: buf is cw*16 x ch*32 pixels
static void scopeline(unsigned *buf, int stride, int x0, int w, int h, const float *v, int n, unsigned col, unsigned bg, unsigned grid)
{
  int x, y, prev = -1;
  // find a rising zero crossing for a steady picture
  int start = 0;
  int i;
  for (i = n / 2; i > 1; i--)
    if ((v[i - 1] < 0) && (v[i] >= 0)) { start = i - w / 2; break; }
  if (start < 0) start = 0;
  if (start + w > n) start = n - w;
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      buf[y * stride + x0 + x] = (y == h / 2) ? grid : bg;
  for (x = 0; x < w; x++)
  {
    float s = v[start + x];
    int yy = (int)(h / 2 - s * (h / 2 - 3));
    int a, b;
    if (yy < 1) yy = 1;
    if (yy > h - 2) yy = h - 2;
    if (prev < 0) prev = yy;
    a = prev < yy ? prev : yy;
    b = prev < yy ? yy : prev;
    for (y = a; y <= b; y++)
    {
      buf[y * stride + x0 + x] = col;
      if (y + 1 < h) buf[(y + 1) * stride + x0 + x] = col;
    }
    prev = yy;
  }
}

static void drawscope(void)
{
  int cw = COLC_W, ch = SCOPE_H;
  unsigned *buf;
  int v;
  static float data[4][1600];
  unsigned bg = theme_color(theme, 0);
  unsigned grid = theme_color(theme, C_LINE);
  static const int cols[4] = {C_RB4, C_RB3, C_RB5, C_RB1};

  panelheaderx(COLC_X, COLC_W, SCOPE_Y, "", 0);
  {
    static const char *sn[4] = {"SID 1", "SID 2", "SID 3", "DIGI"};
    for (v = 0; v < 4; v++)
      printtext(COLC_X + v * COLC_W / 4 + 4, SCOPE_Y, MKCOL(chn[v].mute ? CMUTE : C_HEADERTEXT, C_HEADER), sn[v]);
  }
  buf = fxcanvas_begin(2, cw, ch);
  if (!buf) return;
  for (v = 0; v < 4; v++)
  {
    int w = cw * 16 / 4;
    sid_getlivescope(v, data[v], 1600);
    if (chn[v].mute) memset(data[v], 0, sizeof data[v]);
    scopeline(buf, cw * 16, v * w + 4, w - 8, ch * 32, data[v], 1600, theme_color(theme, cols[v]), bg, grid);
  }
  fxcanvas_draw(2, COLC_X, SCOPE_ROWS_Y);
  for (v = 0; v < ch; v++) ui_addbutton(COLC_X, SCOPE_ROWS_Y + v, cw, BTN_SCOPE, 0);
}

static void drawsample(void)
{
  char buf[100];
  DIGISAMPLE *ds;
  int cw = COLC_W, ch = SMP_WAVE_H;
  unsigned *wb;
  int x, y;
  unsigned bg = theme_color(theme, 0);
  unsigned fg = theme_color(theme, C_RB4);
  unsigned grid = theme_color(theme, C_LINE);
  unsigned lp = theme_color(theme, C_RB3);
  unsigned pos = theme_color(theme, C_RB1);
  int hc = MKCOL(C_HEADERTEXT, C_HEADER);

  // a newly chosen digi instrument shows its sample
  {
    static int lastein = -1;
    if ((editorInfo.einum != lastein) && (digi_isinstrument(editorInfo.einum)) && (digi_instrsample(editorInfo.einum)))
      digicursample = digi_instrsample(editorInfo.einum);
    lastein = editorInfo.einum;
  }
  if ((digicursample < 1) || (digicursample >= MAX_DIGI)) digicursample = 1;
  ds = &digisample[digicursample];
  panelheaderx(COLC_X, COLC_W, SMP_Y, "SAMPLE", 0);
  sprintf(buf, GS_PREV "%02X" GS_NEXT, digicursample);
  printtext(COLC_X + 8, SMP_Y, hc, buf);
  ui_addbutton(COLC_X + 8, SMP_Y, 4, BTN_SMPNUM, -1);
  sprintf(buf, "%-18.18s", ds->length ? ds->name : "(empty)");
  printtext(COLC_X + 13, SMP_Y, MKCOL(C_RB3, C_HEADER), buf);
  ui_drawbutton(COLC_X + COLC_W - 15, SMP_Y, " " GS_PLAY " ", BTN_SMPPLAY, 0, 0);
  ui_drawbutton(COLC_X + COLC_W - 11, SMP_Y, " Editor ", BTN_SMPEDIT, 0, 0);

  wb = fxcanvas_begin(3, cw, ch);
  if (wb)
  {
    int w = cw * 16, h = ch * 32;
    int playpos = (digi_playingsample() == digicursample) ? digi_position() : -1;
    for (y = 0; y < h; y++)
      for (x = 0; x < w; x++)
        wb[y * w + x] = (y == h / 2) ? grid : bg;
    if (ds->length)
    {
      for (x = 0; x < w; x++)
      {
        int a = (int)((long long)x * ds->length / w), b = (int)((long long)(x + 1) * ds->length / w);
        int lo = 127, hi = -128, i;
        int inloop = ds->loop && (a >= ds->loopstart);
        if (b <= a) b = a + 1;
        for (i = a; (i < b) && (i < ds->length); i++)
        {
          int v = ds->data[i] * ds->volume / 100;
          if (v > 127) v = 127;
          if (v < -128) v = -128;
          if (v < lo) lo = v;
          if (v > hi) hi = v;
        }
        {
          int y0 = h / 2 - hi * (h / 2 - 2) / 128, y1 = h / 2 - lo * (h / 2 - 2) / 128;
          for (y = y0; y <= y1; y++)
            if ((y >= 0) && (y < h)) wb[y * w + x] = inloop ? lp : fg;
        }
        if ((playpos >= a) && (playpos < b))
          for (y = 0; y < h; y++) wb[y * w + x] = pos;
      }
    }
    fxcanvas_draw(3, COLC_X, SMP_ROWS_Y);
    for (y = 0; y < ch; y++) ui_addbutton(COLC_X, SMP_ROWS_Y + y, cw, BTN_SMPWAVE, 0);
  }

  fillarea(COLC_X, SMP_INFO_Y, COLC_W, UPPER_END_Y - SMP_INFO_Y + 1, MKCOL(8, C_PANEL), ' ');
  if (ds->length)
  {
    sprintf(buf, "Length %5d   Rate %5d Hz   Base %s", ds->length, ds->rate, notename[ds->basenote]);
    printtext(COLC_X + 1, SMP_INFO_Y, MKCOL(8, C_PANEL), buf);
    if (ds->loop)
      sprintf(buf, "Volume %3d%%   Loop %5d-%-5d   C64 %5d bytes", ds->volume, ds->loopstart, ds->length, digi_bytes(digicursample));
    else
      sprintf(buf, "Volume %3d%%   One shot         C64 %5d bytes", ds->volume, digi_bytes(digicursample));
    printtext(COLC_X + 1, SMP_INFO_Y + 1, MKCOL(8, C_PANEL), buf);
  }
  else
    printtext(COLC_X + 1, SMP_INFO_Y, MKCOL(7, C_PANEL), "Empty slot: load a WAV file or take one from the library");
  {
    int bx = COLC_X + 1, by = SMP_INFO_Y + 3;
    ui_drawbutton(bx, by, " Load WAV ", BTN_SMPLOAD, 0, 0); bx += 11;
    ui_drawbutton(bx, by, " Library ", BTN_SMPLIB, 0, 0); bx += 10;
    ui_drawbutton(bx, by, " Make Digi Ins ", BTN_SMPINS, 0, 0); bx += 16;
    ui_drawbutton(bx, by, " Editor ", BTN_SMPEDIT, 0, 0);
  }
  {
    sprintf(buf, "%s", "SID 6581 (samples via $D418)");
    printtext(COLC_X + 1, SMP_INFO_Y + 5, MKCOL(7, C_PANEL), buf);
  }
}

// ---------------------------------------------------------------------------
// Status area
// ---------------------------------------------------------------------------

static void drawstatusarea(void)
{
  char buf[200];
  int x, c;
  int sc = MKCOL(7, C_PANEL);

  fillarea(0, STATUS_Y - 1, MAX_COLUMNS, 1, MKCOL(8, 0), ' ');
  printblankc(0, STATUS_Y, sc, MAX_COLUMNS);
  printblankc(0, POSITIONS_Y, sc, MAX_COLUMNS);

  x = 1;
  sprintf(buf, " Octave " GS_PREV "%d" GS_NEXT " ", editorInfo.epoctave);
  ui_drawbutton(x, STATUS_Y, buf, BTN_OCTAVE, 0, 0);
  x += strlen(buf) + 1;
  ui_drawbutton(x, STATUS_Y, recordmode ? " " GS_DOT " EDIT MODE " : " JAM MODE  ", BTN_RECORD, 0, recordmode);
  x += 14;
  {
    static const char *aa[3] = {" Advance: all ", " Advance: notes ", " Advance: off "};
    ui_drawbutton(x, STATUS_Y, aa[autoadvance], BTN_AUTOADV, 0, 0);
    x += strlen(aa[autoadvance]) + 1;
  }
  {
    static const char *km[3] = {" Keys: Tracker ", " Keys: DMC ", " Keys: Janko "};
    ui_drawbutton(x, STATUS_Y, km[keypreset], BTN_KEYMODE, 0, 0);
    x += strlen(km[keypreset]) + 1;
  }
  ui_drawbutton(x, STATUS_Y, kbdlayout ? " Kbd: DE " : " Kbd: EN ", BTN_KBDLAYOUT, 0, 0);
  x += 10;
  sprintf(buf, "Step %d", stepsize);
  printtext(x, STATUS_Y, sc, buf);
  x += strlen(buf) + 2;
  ui_drawbutton(x, STATUS_Y, " " GS_UNDO " Undo ", BTN_UNDO, 0, 0);
  x += 9;
  ui_drawbutton(x, STATUS_Y, " " GS_REDO " Redo ", BTN_REDO, 0, 0);
  x += 9;

  // Play status and time
  if (editorInfo.multiplier)
  {
    if (!editorInfo.ntsc)
      sprintf(buf, "%02d%c%02d", timemin, timechar[timeframe/(25* editorInfo.multiplier) & 1], timesec);
    else
      sprintf(buf, "%02d%c%02d", timemin, timechar[timeframe/(30* editorInfo.multiplier) & 1], timesec);
  }
  else
  {
    if (!editorInfo.ntsc)
      sprintf(buf, "%02d%c%02d", timemin, timechar[(timeframe/13) & 1], timesec);
    else
      sprintf(buf, "%02d%c%02d", timemin, timechar[(timeframe/15) & 1], timesec);
  }
  if (isplaying())
  {
    printglyph(MAX_COLUMNS - 22, STATUS_Y, MKCOL(10, C_PANEL), GL_PLAY);
    printtext(MAX_COLUMNS - 20, STATUS_Y, MKCOL(10, C_PANEL), "PLAYING");
  }
  else
  {
    printglyph(MAX_COLUMNS - 22, STATUS_Y, MKCOL(7, C_PANEL), GL_STOP);
    printtext(MAX_COLUMNS - 20, STATUS_Y, sc, "STOPPED");
  }
  printtext(MAX_COLUMNS - 11, STATUS_Y, MKCOL(15, C_PANEL), buf);
  if (songmodified) printtext(MAX_COLUMNS - 4, STATUS_Y, MKCOL(14, C_PANEL), "*");

  // Channel positions of visible channels
  x = 1;
  for (c = chnview; (c < numchannels) && (c < chnview + VISIBLECHANNELS); c++)
  {
    int chnpos = chn[c].songptr;
    int chnrow = chn[c].pattptr/4;
    chnpos--;
    if (chnpos < 0) chnpos = 0;
    if (chnrow > pattlen[chn[c].pattnum]) chnrow = pattlen[chn[c].pattnum];
    if (chnrow >= 100) chnrow -= 100;
    printtext(x, POSITIONS_Y, MKCOL(chn[c].mute ? CMUTE : 7, C_PANEL), trackname(c));
    sprintf(buf, "%03d/%02d", chnpos, chnrow);
    printtext(x + 5, POSITIONS_Y, MKCOL(15, C_PANEL), buf);
    ui_addbutton(x, POSITIONS_Y, 11, BTN_MUTE, c);
    x += 13;
  }
  // SID address and digi
  sprintf(buf, "SID $D400 %s + DIGI (NMI, %s)", editorInfo.sidmodel ? "8580" : "6581", digi_boost() ? "boost" : "$D418");
  printtext(MAX_COLUMNS - 1 - strlen(buf), POSITIONS_Y, sc, buf);

  // Message line
  if (strcmp(statusmessage, shownmessage))
  {
    strcpy(shownmessage, statusmessage);
    messagetimer = 50 * 6;
  }
  printblankc(0, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), MAX_COLUMNS);
  if (buttonhint(hoverbtn))
  {
    printglyph(1, MESSAGE_Y, MKCOL(C_RB5, C_HEADER), GL_INFO);
    printtext(3, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), buttonhint(hoverbtn));
  }
  else if ((messagetimer > 0) && (shownmessage[0]))
  {
    messagetimer--;
    printglyph(1, MESSAGE_Y, MKCOL(C_RB3, C_HEADER), GL_BULLET);
    sprintf(buf, "%.*s", VOL_LABEL_X - 5, shownmessage);
    printtext(3, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), buf);
  }
  else
  {
    if (strlen(loadedsongfilename))
      snprintf(buf, sizeof buf, "%s", loadedsongfilename);
    else
      sprintf(buf, "Untitled song");
    printtext(1, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), buf);
    printtext(VOL_LABEL_X - 75, MESSAGE_Y, MKCOL(C_BUTTONHI == C_HEADER ? 7 : C_RB5, C_HEADER),
      "F1 Play  F4 Stop  F5-F8 Editors  F9 Export  F10 Load  F11 Save  F12 Help");
  }
  hoverbtn = 0;

  // Output volume slider
  {
    int filled = (mastervolume + 2) / 5;
    printglyph(VOL_LABEL_X, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), mastervolume ? GL_SPEAKER : GL_MUTE);
    printtext(VOL_LABEL_X + 1, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), " Vol");
    for (c = 0; c < VOL_W; c++)
    {
      int col = c < 12 ? C_RB4 : (c < 17 ? C_RB3 : C_RB1);
      if ((c == filled - 1) || ((!filled) && (!c)))
        printglyph(VOL_X + c, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), GL_SLIDERKNOB);
      else if (c < filled)
        printglyph(VOL_X + c, MESSAGE_Y, MKCOL(col, C_HEADER), GL_SLIDERON);
      else
        printglyph(VOL_X + c, MESSAGE_Y, MKCOL(C_PANEL, C_HEADER), GL_SLIDEROFF);
    }
    sprintf(buf, "%3d%%", mastervolume);
    printtext(VOL_X + VOL_W + 1, MESSAGE_Y, MKCOL(C_HEADERTEXT, C_HEADER), buf);
    ui_addbutton(VOL_LABEL_X, MESSAGE_Y, VOL_W + 6 + 5, BTN_VOLUME, 0);
  }
}

// ---------------------------------------------------------------------------
// Tooltips: name and shortcut of the button under the mouse pointer, shown
// after the pointer rested on it for 2 seconds
// ---------------------------------------------------------------------------

static int tooltip(int id, const char **name, const char **keys)
{
  *keys = "";
  switch (id)
  {
    case BTN_NEW: *name = "New song"; break;
    case BTN_OPEN: *name = "Load song"; *keys = "F10"; break;
    case BTN_SAVE: case BTN_SAVEAS: *name = "Save song (CTRL+S: directly)"; *keys = "F11"; break;
    case BTN_INSLOAD: *name = "Load instrument"; *keys = "F10 in the instrument editor"; break;
    case BTN_INSSAVE: *name = "Save instrument"; *keys = "F11 in the instrument editor"; break;
    case BTN_EXPORTSID: *name = "Export SID file"; *keys = "F9"; break;
    case BTN_EXPORTPRG: *name = "Export C64 program (.prg)"; break;
    case BTN_EXPORTAUDIO: *name = "Export audio (WAV / MP3)"; *keys = "CTRL+F9"; break;
    case BTN_EXPORTVIDEO: *name = "Export MP4 video"; *keys = "CTRL+SHIFT+F9"; break;
    case BTN_THEME: *name = "Colour scheme (23 looks, live preview)"; break;
    case BTN_HELP: *name = "Keyboard reference and manual"; *keys = "F12"; break;
    case BTN_INFO: *name = "What's new in this version, then credits and licenses"; break;
    case BTN_MANUAL: *name = "The complete manual"; break;
    case BTN_HISTORY: *name = "The history of SID music on the C64"; break;
    case BTN_QUIT: *name = "Quit C64 DigiGoat"; break;
    case BTN_PLAY: *name = "Play from the beginning"; *keys = "F1 (SHIFT+F1: follow)"; break;
    case BTN_PLAYPOS: *name = "Play from the orderlist position"; *keys = "F2 (SHIFT+F2: follow)"; break;
    case BTN_PLAYPATT: *name = "Play the current pattern"; *keys = "F3 (SHIFT+F3: follow)"; break;
    case BTN_STOP: *name = "Stop"; *keys = "F4"; break;
    case BTN_FOLLOW: *name = "Follow the play position"; *keys = "SHIFT+F1 / F2 / F3"; break;
    case BTN_SIDS1: case BTN_SIDS2: case BTN_SIDS4: case BTN_SIDS8: *name = "Number of SID chips"; break;
    case BTN_MODEL: *name = "C64 DigiGoat 1.3 is made for the old SID (6581); a PRG warns on an 8580"; break;
    case BTN_DIGIDEPTH: *name = "Digi range: Full = normal 4 bit samples, Clean = SID voices stay louder (see the manual)"; break;
    case BTN_NTSC: *name = "PAL / NTSC timing"; break;
    case BTN_SPEED: *name = "Speed multiplier"; *keys = "SHIFT+F5 / SHIFT+F6"; break;
    case BTN_HR: *name = "Hard restart ADSR"; *keys = "SHIFT+F7"; break;
    case BTN_FV: *name = "Fine vibrato"; break;
    case BTN_PO: *name = "Pulse optimization"; break;
    case BTN_RO: *name = "Realtime command optimization"; break;
    case BTN_INT: *name = "reSID interpolation"; *keys = "SHIFT+F9"; break;
    case BTN_FP: *name = "reSID-fp (distortion emulation)"; break;
    case BTN_STEREO: *name = "Mono / stereo width of the editor"; *keys = "right click: back"; break;
    case BTN_OCTAVE: *name = "Octave for note entry"; *keys = "/ and *"; break;
    case BTN_RECORD: *name = "Edit mode / jam mode"; *keys = "SPACE"; break;
    case BTN_AUTOADV: *name = "Autoadvance mode"; *keys = "SHIFT+Z"; break;
    case BTN_KEYMODE: *name = "Note entry keys (Tracker, DMC, Janko)"; break;
    case BTN_KBDLAYOUT: *name = "Keyboard layout EN / DE"; break;
    case BTN_UNDO: *name = "Undo"; *keys = "CTRL+Z"; break;
    case BTN_REDO: *name = "Redo"; *keys = "CTRL+Y"; break;
    case BTN_PIANO: *name = "Piano keyboard on / off"; *keys = "CTRL+B"; break;
    case BTN_MIDI: *name = "MIDI keyboard (device, test)"; break;
    case BTN_PIANOKEY: *name = "Click a key to play the note (current instrument and voice)"; break;
    case BTN_CHNVIEW: *name = "Show the voices of these SIDs"; break;
    case BTN_ORDVIEW: *name = "Scroll the orderlist voices"; break;
    case BTN_SUBTUNE: *name = "Subtune"; *keys = "< > in the orderlist"; break;
    case BTN_ORDEDIT: *name = "Orderlist editor: all voices of all SIDs, copy, duplicate, move, transpose ..."; *keys = "CTRL+O"; break;
    case BTN_ORDLAYOUT: *name = "Orderlist view: classic (voices as rows) or like the orderlist editor (positions as rows, view only)"; *keys = "CTRL+SHIFT+O"; break;
    case BTN_JOIN: *name = "Join Songs: load other songs as subtunes or as a medley"; *keys = "SHIFT+F10"; break;
    case BTN_INSTRNUM: *name = "Instrument"; *keys = "- +"; break;
    case BTN_MUTE: *name = "Mute voice"; *keys = "SHIFT+F4"; break;
    case BTN_SOLO: *name = "Solo voice"; break;
    case BTN_PATTNUM: *name = "Pattern of this voice (right click: previous)"; *keys = "< >"; break;
    case BTN_SIDADDR: *name = "SID chips and addresses"; break;
    case BTN_LIBRARY: *name = "Instrument library"; *keys = "CTRL+L"; break;
    case BTN_RANDOMINS: *name = "Random instrument generator"; *keys = "CTRL+R"; break;
    case BTN_ADSRGRAPH: *name = "ADSR envelope"; break;
    case BTN_VOLUME: *name = "Output volume"; break;
    case BTN_TRANSUP: *name = "Transpose half step up"; *keys = "SHIFT+Q"; break;
    case BTN_TRANSDN: *name = "Transpose half step down"; *keys = "SHIFT+A"; break;
    case BTN_OCTUP: *name = "Transpose octave up"; *keys = "SHIFT+W"; break;
    case BTN_OCTDN: *name = "Transpose octave down"; *keys = "SHIFT+S"; break;
    case BTN_MARKUP: *name = "Mark pattern upwards"; *keys = "SHIFT+CRSR UP"; break;
    case BTN_MARKDN: *name = "Mark pattern downwards"; *keys = "SHIFT+CRSR DOWN"; break;
    case BTN_MARKALL: *name = "Mark / unmark entire pattern"; *keys = "SHIFT+L"; break;
    case BTN_PATTPREV: *name = "Select previous pattern"; *keys = "SHIFT+CRSR LEFT"; break;
    case BTN_PATTNEXT: *name = "Select next pattern"; *keys = "SHIFT+CRSR RIGHT"; break;
    case BTN_CUT: *name = "Cut pattern"; *keys = "SHIFT+X"; break;
    case BTN_COPY: *name = "Copy pattern"; *keys = "SHIFT+C"; break;
    case BTN_PASTE: *name = "Paste pattern"; *keys = "SHIFT+V"; break;
    case BTN_IMPROVE: *name = "Improve the current subtune (drums, bass, slides, vibrato, echo ...)"; *keys = "CTRL+I"; break;
    case BTN_COMPOSE: *name = "New song: genre and subgenre templates, random pieces"; *keys = "CTRL+G"; break;
    case BTN_MIDIFILE: *name = "Import a MIDI file as a new song (1-8 SIDs)"; *keys = "CTRL+F"; break;
    case BTN_BASS: *name = "Bass, chords and arpeggios for the voice of the cursor"; *keys = "CTRL+P"; break;
    case BTN_BEAT: *name = "Beat editor: drum pattern for the channel of the cursor"; *keys = "CTRL+D"; break;
    case BTN_SPEECH: *name = "Speech generator: English text on the channel of the cursor"; *keys = "CTRL+K"; break;
    default: return 0;
  }
  return 1;
}


static void drawtooltip(void)
{
  clearclip();
  static int tipid = BTN_NONE, tipx = -1, tipy = -1, tipclicked = 0;
  static Uint32 tipstart = 0;
  int param = 0;
  int id = ui_hitbutton(mousex, mousey, &param);
  const char *name, *keys;
  char buf[160];
  int len, x, y;

  if ((id != tipid) || (mousex != tipx) || (mousey != tipy))
  {
    tipid = id;
    tipx = mousex;
    tipy = mousey;
    tipstart = SDL_GetTicks();
    tipclicked = 0;
    return;
  }
  if (mouseb) tipclicked = 1;
  if ((tipclicked) || (id == BTN_NONE)) return;
  if (SDL_GetTicks() - tipstart < TOOLTIPDELAY) return;
  if (!tooltip(id, &name, &keys)) return;

  if (keys[0]) snprintf(buf, sizeof buf, " %s   %s ", name, keys);
  else snprintf(buf, sizeof buf, " %s ", name);
  len = strlen(buf);
  x = mousex - 1;
  if (x + len > MAX_COLUMNS) x = MAX_COLUMNS - len;
  if (x < 0) x = 0;
  y = mousey + 1;
  if (y >= MAX_ROWS - 1) y = mousey - 1;
  printtext(x, y, MKCOL(C_PANEL, C_TOOLTIP), buf);
  if (keys[0]) printtext(x + 1 + strlen(name) + 3, y, MKCOL(C_BEATROW, C_TOOLTIP), keys);
}

void printstatus(void)
{
  clearclip();
  cleardimrect();
  menu = 0;
  numuibuttons = 0;

  drawtoolbar();
  drawsettingsbar();
  // the upper block: background with gaps between the panels
  fillarea(0, ORD_Y, MAX_COLUMNS, UPPER_END_Y - ORD_Y + 1, MKCOL(8, 0), ' ');
  draworderlist();
  drawnames();
  drawmemory();
  drawinstrument();
  drawtables();
  drawscope();
  drawsample();
  drawpatterns();
  drawstatusarea();
}

void resettime(void)
{
  timemin = 0;
  timesec = 0;
  timeframe = 0;
}

void incrementtime(void)
{
  timeframe++;
  if (!editorInfo.ntsc)
  {
    if (((editorInfo.multiplier) && (timeframe >= PALFRAMERATE* (int)editorInfo.multiplier))
        || ((!editorInfo.multiplier) && (timeframe >= PALFRAMERATE/2)))
    {
      timeframe = 0;
      timesec++;
    }
  }
  else
  {
    if (((editorInfo.multiplier) && (timeframe >= NTSCFRAMERATE* (int)editorInfo.multiplier))
        || ((!editorInfo.multiplier) && (timeframe >= NTSCFRAMERATE/2)))
    {
      timeframe = 0;
      timesec++;
    }
  }
  if (timesec == 60)
  {
    timesec = 0;
    timemin++;
    timemin %= 60;
  }
}
