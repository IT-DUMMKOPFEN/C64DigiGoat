//
// C64 DigiGoat screen layout (character cell coordinates), ProTracker style:
//
//   toolbar / settings
//   +--------------------+--------------------+--------------------+
//   | ORDERLIST          | INSTRUMENT         | QUADRASCOPE        |
//   | SONG INFO          | (ADSR / digi info) |                    |
//   | DIGI MEMORY        | TABLES             | SAMPLE             |
//   +--------------------+--------------------+--------------------+
//   |  SID 1     |  SID 2     |  SID 3     |  DIGI                 |
//   |  pattern rows of the 4 tracks with VU bars                    |
//   +---------------------------------------------------------------+
//   status / positions / messages
//

#ifndef GLAYOUT_H
#define GLAYOUT_H

// Toolbar & settings bar
#define TOOLBAR_Y 0
#define SETTINGS_Y 1

// Upper block: three columns
#define COLA_X 0
#define COLA_W 46
#define COLB_X 47
#define COLB_W 45
#define COLC_X 93
#define COLC_W 47

// Orderlist (column A)
#define ORD_PANEL_X COLA_X
#define ORD_PANEL_W COLA_W
#define ORD_Y 2                       // orderlist header
#define ORD_ROWS_Y 3
#define VISIBLEORDERCHNS 4
#define ORD_LABEL_W 6
#define ORD_X (ORD_PANEL_X + ORD_LABEL_W)

// Song info (column A)
#define NAMES_PANEL_X COLA_X
#define NAMES_PANEL_W COLA_W
#define NAMES_Y 8
#define NAMES_ROWS_Y (NAMES_Y + 1)
#define NAMES_X (NAMES_PANEL_X + 1)
#define NAMES_VAL_X (NAMES_PANEL_X + 11)

// Digi memory / song statistics (column A)
#define MEM_Y 13
#define MEM_ROWS_Y 14

// Instrument (column B)
#define INS_PANEL_X COLB_X
#define INS_PANEL_W COLB_W
#define INS_Y 2                       // instrument header
#define INS_ROWS_Y 3
#define INS_COL1_X (INS_PANEL_X + 1)
#define INS_COL2_X (INS_PANEL_X + 23)
#define INS_VAL_OFS 16                // offset of the hex value inside a column
#define INS_NAME_X (INS_PANEL_X + 17)

#define ADSR_Y 8                      // ADSR graph (3 rows) below the instrument
#define ADSR_W 27                     // graph width in cells

// Tables (column B)
#define TBL_PANEL_X COLB_X
#define TBL_PANEL_W COLB_W
#define TBL_Y 12                      // table header
#define TBL_ROWS_Y 13
#define TBL_X(t) (TBL_PANEL_X + 1 + (t) * 11)

// Quadrascope and sample (column C)
#define SCOPE_Y 2
#define SCOPE_ROWS_Y 3
#define SCOPE_H 7
#define SMP_Y 11
#define SMP_ROWS_Y 12
#define SMP_WAVE_H 4
#define SMP_INFO_Y (SMP_ROWS_Y + SMP_WAVE_H)

// Pattern editor: 4 big tracks
#define UPPER_END_Y 21                // last row of the upper block
#define PATT_X 0
#define PATT_Y 22                     // panel header row
#define PATT_TOOLS_Y 23               // pattern tool buttons (transpose, mark, cut ...)
#define PATT_CHNHDR_Y 24              // channel header row
#define PATT_ROWS_Y 25                // first pattern row
#define PATT_W 140
#define VISIBLECHANNELS 4
#define CHN_W 35                      // width of one track
#define CHN_BOX(i) (PATT_X + (i) * CHN_W)
#define CHN_X(i) (CHN_BOX(i) + 12)    // the row number is at CHN_X - 1, the note at CHN_X + 3
#define CHN_VU_X(i) (CHN_BOX(i) + 2)
#define CHN_OFS 0

// Bottom status area
#define STATUS_Y 47
#define POSITIONS_Y 48
#define MESSAGE_Y 49

// Output volume slider at the bottom right (20 steps of 5%)
#define VOL_W 20
#define VOL_X (MAX_COLUMNS - 1 - 5 - VOL_W)
#define VOL_LABEL_X (VOL_X - 6)

// (the DigiGoat piano keyboard is not part of DigiGoat)
extern unsigned showpiano;

#endif
