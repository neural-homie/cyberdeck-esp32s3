// Screen layouts. Pure drawing from a UiState snapshot, no hardware access.
#pragma once
#include <stdint.h>
#include "gfx.h"
#include "runner.h"

// Home menu order must match SCR_SYSTEM..SCR_FILES. Screens after SCR_FILES are not on the menu.
// SCR_NOTES is the list, SCR_NOTE the editor. SCR_DOODLES is the gallery, SCR_DOODLE the canvas.
enum Screen : uint8_t { SCR_BOOT, SCR_HOME, SCR_SYSTEM, SCR_SCAN, SCR_COMMS, SCR_NOTES, SCR_DOODLES, SCR_RUNNER,
                        SCR_TOOLS, SCR_FILES,
                        SCR_NOTE, SCR_DOODLE, SCR_TOUCHCAL };

// Touch calibration targets (screen px), tapped in this order.
#define CAL_POINTS 4
extern const int16_t CAL_TARGETS[CAL_POINTS][2];

#define MENU_COUNT   8
#define MENU_ROWS    6    // home menu items visible at once
#define MAX_NETS     32
#define MAX_CHAT     40
#define CHAT_COLS    40
#define MAX_FILES    48
#define BOOT_LINES   7
#define SCAN_ROWS    10   // list rows visible on the SCAN screen
#define FILE_ROWS    10   // list rows visible on the FILES screen
#define MAX_NOTES    64
#define NOTE_MAX     4000 // characters in one note
#define NOTE_COLS    46   // characters per line in the note editor
#define NOTE_ROWS    7    // list rows visible on the NOTES screen (row 0 of the list is "+ NEW NOTE")

// Doodle canvas: one byte per pixel, 0 = empty, 1..DOODLE_COLORS = a palette colour. The tool strip is below it.
#define DOODLE_W      SCREEN_W
#define DOODLE_H      200
#define DOODLE_BYTES  (DOODLE_W * DOODLE_H)
#define DOODLE_COLORS 4
#define DOODLE_SIZES  3
#define DOODLE_UNDO   10   // undo steps, one whole canvas each
#define DOODLE_CURSOR_R 7  // reach of the trackball cursor's arms
#define MAX_DOODLES   48
#define DOODLE_COLS   3    // gallery grid (cell 0 is "+ NEW")
#define DOODLE_ROWS   3
#define THUMB_W       80   // DOODLE_W / 4
#define THUMB_H       50
#define THUMB_BYTES   (THUMB_W * THUMB_H)

struct NetInfo  { char ssid[33]; int8_t rssi; uint8_t channel; bool secure; };
struct ChatLine { char text[CHAT_COLS + 1]; uint8_t kind; int16_t rssi; };  // kind: 0 system, 1 me, 2 them
struct FileEntry { char name[40]; bool dir; uint32_t size; };
struct NoteInfo { uint16_t id; uint16_t size; char title[40]; };   // stored as <id>.txt; title = first line
struct BootLine { char label[24]; uint8_t status; };  // 0 pending, 1 ok, 2 fail, 3 skipped

struct UiState {
  Screen screen = SCR_BOOT;
  uint32_t ms = 0;               // animation clock
  int menuSel = 0, menuTop = 0;  // home menu: selected item, first one on screen

  // board capabilities (set once at boot)
  bool touchUi = false;          // touchscreen: tap/drag hints, "<" back in the header, footer buttons
  bool hasRadio = true;          // false = no LoRa on this board: COMMS is greyed out
  bool radioAddon = false;       // the radio is a module the user wires up, so "missing" may mean bad wiring
  const char* radioName = "SX1262";
  const char* boardName = "T-DECK";

  // power
  int battPct = 0;
  float battV = 0;

  // boot
  BootLine boot[BOOT_LINES];
  int bootCount = 0;
  int bootTotal = BOOT_LINES;    // steps this board runs, for the progress bar

  // system
  char chip[24] = "";
  int cpuMhz = 0, cores = 0;
  uint32_t flashMB = 0;
  uint32_t heapFree = 0, heapTotal = 0, psramFree = 0, psramTotal = 0;
  uint32_t uptimeS = 0;
  char mac[18] = "";
  bool radioOk = false, inputOk = false, sdOk = false;   // inputOk: keyboard (T-Deck) or touch panel

  // scan
  bool scanning = false;
  int netCount = 0, netSel = 0, netScroll = 0;
  NetInfo nets[MAX_NETS];

  // comms
  ChatLine chat[MAX_CHAT];
  int chatCount = 0;
  int unread = 0;
  char input[101] = "";
  char callsign[16] = "";
  float freqMhz = 0;
  int lastRssi = 0;

  // on-screen keyboard (touch boards; screens that take text)
  bool kbOpen = false;
  uint8_t kbLayer = 0;           // 0 letters, 1 numbers, 2 more symbols
  char kbPress = 0;              // last key pressed, highlighted for a moment
  uint32_t kbPressMs = 0;

  // notes
  bool notesOk = false;          // storage mounted (it holds the doodles too)
  int noteCount = 0, noteSel = 0, noteTop = 0;   // list: sel 0 is "+ NEW NOTE", note i is at sel i + 1
  NoteInfo notes[MAX_NOTES];     // newest first
  uint16_t noteId = 0;           // note in the editor; 0 = not saved yet
  char note[NOTE_MAX + 1] = "";
  int noteCur = 0;               // cursor, as an index into note[]
  int noteLine = 0;              // first wrapped line on screen
  bool noteDirty = false, noteFailed = false;    // unsaved changes; the last save didn't work
  bool confirm = false;          // the next DELETE / ERASE press does it

  // doodles. The .ino allocates the three buffers when the gallery is first opened
  int doodleCount = 0, doodleSel = 0, doodleTop = 0;   // gallery: sel 0 is "+ NEW", doodle i at sel i + 1; top is a row
  uint16_t doodles[MAX_DOODLES]; // ids, newest first
  uint8_t* doodleThumbs = nullptr;   // MAX_DOODLES * THUMB_BYTES, same order
  uint8_t* doodle = nullptr;     // DOODLE_BYTES: the open canvas
  uint8_t* doodleUndo = nullptr; // DOODLE_UNDO * DOODLE_BYTES
  int doodleUndoNext = 0, doodleUndoCount = 0;
  uint16_t doodleId = 0;         // 0 = not saved yet
  bool doodleDirty = false, doodleFailed = false;      // unsaved changes; the last save didn't work
  uint8_t doodleColor = 1, doodleSize = 1;
  bool doodleErase = false;
  bool doodlePen = false;        // pen on the canvas (finger down, or toggled by the trackball click)
  int doodleX = DOODLE_W / 2, doodleY = DOODLE_H / 2;  // where the pen is

  // the RUNNER game
  Runner run;

  // touch calibration
  int calStep = 0;               // index of the crosshair to tap next
  bool calFailed = false;        // last attempt's points didn't agree; asking again

  // tools
  int toolSel = 0;
  int brightness = 12;
  bool scanlines = true, glow = true;

  // files
  char path[96] = "/";
  int fileCount = 0, fileSel = 0, fileScroll = 0;
  FileEntry files[MAX_FILES];
  float sdUsedGB = 0, sdTotalGB = 0;
  const char* title = "";
};

extern const char* const MENU_LABELS[MENU_COUNT];

void drawScreen(Canvas& g, const UiState& s);
bool uiGlow(const UiState& s);              // the glow setting, but off in RUNNER: it costs about half the frame rate

// On-screen keyboard. It covers everything from KB_TOP down.
#define KB_TOP 117
enum KbCode : char { KB_HIDE = 1, KB_LETTERS, KB_NUMBERS, KB_SYMBOLS, KB_LEFT, KB_RIGHT };   // other keys: '\b', '\n', ASCII
bool uiKeyboardUp(const UiState& s);        // open, and this screen takes text
int uiNoteRows(const UiState& s);           // text lines the note editor shows (fewer above the keyboard)

// Touch: what is under screen point (x, y) on the current screen. Lives next to the drawing code
// so layout and hit areas stay in one place. index: absolute list row (scroll already applied),
// a key's character or KbCode (HIT_KEY, also the doodle tool strip), a RunKey (HIT_KEY in RUNNER), or the
// position in the text (HIT_TEXT).
enum HitKind : uint8_t { HIT_NONE, HIT_BACK, HIT_ITEM, HIT_ACTION, HIT_KEY, HIT_TEXT };
struct UiHit { HitKind kind; int index; };
UiHit uiHitTest(const UiState& s, int x, int y);

// RUNNER's screen, in runner_art.cpp. Used by drawScreen() and uiHitTest().
void drawRunner(Canvas& g, const UiState& s);
UiHit runnerHit(int x, int y);
