// Desktop preview for the cyberdeck UI.
//
// Renders every screen through the SAME drawing code the firmware uses (Cyberdeck/gfx.cpp + ui.cpp)
// and writes PNGs, so UI changes can be checked without flashing.
//
//   make preview                       -> build/preview/<scene>.png (2x) + all.png (1x sheet) for the T-Deck,
//                                         es3c28p_<scene>.png + all_es3c28p.png for the 2.8" touch board
//   build/preview/render OUTDIR [--scale N] [--only NAME]
//
// To preview a new screen or state: add a scene to SCENES below.
// No dependencies beyond a C++17 compiler (PNG writer is built in, uncompressed).

#include "gfx.h"
#include "ui.h"
#include "notes.h"
#include "doodle.h"
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>

// ------------------------------------------------------------------ minimal PNG writer
static uint32_t crcTable[256];
static void crcInit() {
  for (uint32_t n = 0; n < 256; n++) {
    uint32_t c = n;
    for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    crcTable[n] = c;
  }
}
static uint32_t crc(const uint8_t* d, size_t n, uint32_t c = 0xFFFFFFFFu) {
  for (size_t i = 0; i < n; i++) c = crcTable[(c ^ d[i]) & 0xFF] ^ (c >> 8);
  return c;
}
static void be32(std::vector<uint8_t>& v, uint32_t x) {
  v.push_back(x >> 24); v.push_back(x >> 16); v.push_back(x >> 8); v.push_back(x);
}
static void chunk(FILE* f, const char* type, const std::vector<uint8_t>& data) {
  std::vector<uint8_t> buf;
  be32(buf, (uint32_t)data.size());
  buf.insert(buf.end(), type, type + 4);
  buf.insert(buf.end(), data.begin(), data.end());
  uint32_t c = crc(buf.data() + 4, buf.size() - 4) ^ 0xFFFFFFFFu;
  be32(buf, c);
  fwrite(buf.data(), 1, buf.size(), f);
}
static bool writePng(const char* path, const std::vector<uint8_t>& rgb, int w, int h) {
  FILE* f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "cannot write %s\n", path); return false; }
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  fwrite(sig, 1, 8, f);
  std::vector<uint8_t> ihdr;
  be32(ihdr, w); be32(ihdr, h);
  ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});           // 8-bit RGB
  chunk(f, "IHDR", ihdr);

  std::vector<uint8_t> raw;                           // filter byte 0 + row
  raw.reserve((size_t)(w * 3 + 1) * h);
  for (int y = 0; y < h; y++) {
    raw.push_back(0);
    raw.insert(raw.end(), rgb.begin() + (size_t)y * w * 3, rgb.begin() + (size_t)(y + 1) * w * 3);
  }
  std::vector<uint8_t> z = {0x78, 0x01};              // zlib header, stored blocks
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
  for (size_t off = 0; off < raw.size() || off == 0;) {
    size_t n = raw.size() - off > 65535 ? 65535 : raw.size() - off;
    z.push_back(off + n == raw.size() ? 1 : 0);
    z.push_back(n & 0xFF); z.push_back(n >> 8);
    z.push_back(~n & 0xFF); z.push_back((~n >> 8) & 0xFF);
    z.insert(z.end(), raw.begin() + off, raw.begin() + off + n);
    off += n;
    if (n == 0) break;
  }
  be32(z, (b << 16) | a);
  chunk(f, "IDAT", z);
  chunk(f, "IEND", {});
  fclose(f);
  return true;
}

// ------------------------------------------------------------------ rendering
static uint16_t fb[SCREEN_W * SCREEN_H];

// Draw the state and post-process exactly like the device does; returns 320x240 RGB888.
static std::vector<uint8_t> render(const UiState& s) {
  Canvas g;
  g.fb = fb;
  drawScreen(g, s);
  std::vector<uint8_t> rgb(SCREEN_W * SCREEN_H * 3);
  uint8_t row[SCREEN_W * 2];
  for (int y = 0; y < SCREEN_H; y++) {
    composeRow(fb, y, row, uiGlow(s), s.scanlines);
    for (int x = 0; x < SCREEN_W; x++) {
      uint16_t c = (row[2 * x] << 8) | row[2 * x + 1];
      uint8_t r = (c >> 11) << 3, gg = ((c >> 5) & 63) << 2, bb = (c & 31) << 3;
      uint8_t* p = &rgb[(y * SCREEN_W + x) * 3];
      p[0] = r | r >> 5; p[1] = gg | gg >> 6; p[2] = bb | bb >> 5;
    }
  }
  return rgb;
}

static std::vector<uint8_t> upscale(const std::vector<uint8_t>& src, int w, int h, int k) {
  std::vector<uint8_t> out((size_t)w * k * h * k * 3);
  for (int y = 0; y < h * k; y++)
    for (int x = 0; x < w * k; x++)
      memcpy(&out[((size_t)y * w * k + x) * 3], &src[((size_t)(y / k) * w + x / k) * 3], 3);
  return out;
}

// ------------------------------------------------------------------ sample data
static void chat(UiState& s, int kind, const char* t, int rssi = 0) {
  ChatLine& l = s.chat[s.chatCount++];
  snprintf(l.text, sizeof l.text, "%s", t);
  l.kind = kind;
  l.rssi = rssi;
}

static void baseline(UiState& s) {
  s = UiState();
  s.title = DECK_TITLE;
  s.battPct = 87; s.battV = 4.02f;
  s.radioOk = true; s.inputOk = true; s.sdOk = true;
  snprintf(s.callsign, sizeof s.callsign, "DECK-7F3A");
  s.freqMhz = LORA_FREQ_MHZ;
  s.ms = 5200;
  s.brightness = DEFAULT_BRIGHTNESS; s.scanlines = DEFAULT_SCANLINES; s.glow = DEFAULT_GLOW;
  snprintf(s.chip, sizeof s.chip, "ESP32-S3 REV 0.2");
  s.cores = 2; s.cpuMhz = 240; s.flashMB = 16;
  s.psramFree = 8000000; s.psramTotal = 8386295; s.heapFree = 251 * 1024; s.heapTotal = 372 * 1024;
  s.uptimeS = 4521;
  snprintf(s.mac, sizeof s.mac, "DC:54:75:C8:7F:3A");
}

static void nets(UiState& s) {
  const char* ss[] = {"NEON_GRID", "Mojave Base 5G", "", "corp-guest", "WASTELAND-NET", "DESERT_REPEATER",
                      "xfinitywifi", "Camp Spectre", "pixel_7a_hotspot", "HP-Print-3C-OfficeJet", "RV_Park_Free", "SCRAP-MESH"};
  int8_t rs[] = {-41, -52, -58, -63, -66, -70, -72, -77, -79, -84, -88, -91};
  uint8_t ch[] = {6, 11, 1, 6, 3, 11, 1, 9, 6, 11, 4, 1};
  bool sec[] = {1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 1};
  s.netCount = 12;
  for (int i = 0; i < 12; i++) {
    snprintf(s.nets[i].ssid, sizeof s.nets[i].ssid, "%s", ss[i]);
    s.nets[i].rssi = rs[i]; s.nets[i].channel = ch[i]; s.nets[i].secure = sec[i];
  }
}

static void files(UiState& s) {
  const char* fn[] = {"LOGS", "MAPS", "MUSIC", "notes.txt", "festival_map.png", "callsigns.csv", "readme.md"};
  bool dir[] = {1, 1, 1, 0, 0, 0, 0};
  uint32_t sz[] = {0, 0, 0, 2210, 1843200, 512, 9100};
  s.fileCount = 7;
  for (int i = 0; i < 7; i++) {
    snprintf(s.files[i].name, sizeof s.files[i].name, "%s", fn[i]);
    s.files[i].dir = dir[i]; s.files[i].size = sz[i];
  }
  snprintf(s.path, sizeof s.path, "/");
  s.sdUsedGB = 3.2f; s.sdTotalGB = 29.7f;
}

static const char* const NOTE_TEXT =
  "packing list\n\n- spare 18650 cells x4\n- usb-c cable, the long one\n- ra-01 module and antenna\n"
  "- headlamp, tape, zip ties\n\nmeet the others at the water tank by 9, then walk over to the scrap tower together. "
  "bring the good speaker if it still holds a charge.";

static void notes(UiState& s) {
  const char* tt[] = {"packing list", "ideas for the next build", "wifi at the shop: ask sam", "call the parts place monday",
                      "frequencies to try", "groceries", "lyrics?", "book list"};
  uint16_t sz[] = {272, 1204, 61, 38, 415, 92, 733, 150};
  s.notesOk = true;
  s.noteCount = 8;
  for (int i = 0; i < 8; i++) {
    s.notes[i].id = 9 - i; s.notes[i].size = sz[i];
    snprintf(s.notes[i].title, sizeof s.notes[i].title, "%s", tt[i]);
  }
}

// A note open in the editor with the cursor at the end, and the on-screen keyboard up where there is one.
static void note(UiState& s, const char* text, uint16_t id = 9) {
  s.screen = SCR_NOTE;
  s.noteId = id;
  snprintf(s.note, sizeof s.note, "%s", text);
  s.noteCur = (int)strlen(s.note);
  s.kbOpen = true;
  s.ms = 5700;
  noteShowCursor(s);
}

// ---- doodles, drawn with the real pen code
static uint8_t doodlePx[DOODLE_BYTES], doodleUndoPx[DOODLE_UNDO * DOODLE_BYTES], doodleThumbs[MAX_DOODLES * THUMB_BYTES];

static void doodleBuffers(UiState& s) {
  memset(doodlePx, 0, sizeof doodlePx);
  s.doodle = doodlePx; s.doodleUndo = doodleUndoPx; s.doodleThumbs = doodleThumbs;
  s.notesOk = true;
}

static void stroke(UiState& s, char color, int size, std::vector<std::pair<int, int>> pts) {
  DoodleArea a;
  if (color == 'e') s.doodleErase = true; else doodleKey(s, color);
  s.doodleSize = size;
  for (auto& p : pts) doodlePenTo(s, p.first, p.second, a);
  s.doodlePen = false;
}

static void arc(UiState& s, char color, int size, int cx, int cy, int rx, int ry, float from = 0, float to = 6.3f) {
  std::vector<std::pair<int, int>> pts;
  for (float a = from; a <= to; a += 0.15f) pts.push_back({cx + (int)(cosf(a) * rx), cy + (int)(sinf(a) * ry)});
  stroke(s, color, size, pts);
}

static void picture(UiState& s, int which) {
  memset(s.doodle, 0, DOODLE_BYTES);
  switch (which % 4) {
    case 0:                                          // desert: sun, dunes, cactus
      arc(s, '3', 2, 250, 45, 22, 22);
      stroke(s, '2', 1, {{0, 160}, {50, 148}, {110, 162}, {180, 146}, {250, 160}, {319, 150}});
      stroke(s, '1', 2, {{90, 158}, {91, 60}});
      stroke(s, '1', 2, {{91, 115}, {62, 112}, {60, 85}});
      stroke(s, '1', 2, {{91, 100}, {120, 98}, {122, 72}});
      stroke(s, '4', 0, {{86, 54}, {91, 46}, {96, 54}});
      break;
    case 1:                                          // saucer with a beam
      arc(s, '2', 1, 160, 70, 70, 18);
      arc(s, '1', 1, 160, 58, 32, 26, 3.14f, 6.3f);
      stroke(s, '3', 0, {{125, 92}, {95, 180}, {225, 180}, {195, 92}});
      stroke(s, '4', 2, {{120, 71}, {121, 71}}); stroke(s, '4', 2, {{160, 76}, {161, 76}}); stroke(s, '4', 2, {{200, 71}, {201, 71}});
      break;
    case 2:                                          // face
      arc(s, '1', 2, 160, 100, 75, 75);
      stroke(s, '3', 2, {{135, 75}, {135, 88}}); stroke(s, '3', 2, {{185, 75}, {185, 88}});
      arc(s, '4', 1, 160, 105, 42, 35, 0.3f, 2.9f);
      break;
    case 3:                                          // handwriting-size scribble
      for (int i = 0; i < 5; i++) arc(s, "12341"[i], 0, 50 + i * 55, 100, 24, 40);
      stroke(s, '2', 0, {{20, 170}, {80, 160}, {140, 172}, {200, 160}, {300, 170}});
      break;
  }
}

static void doodles(UiState& s, int n) {
  s.screen = SCR_DOODLES;
  doodleBuffers(s);
  s.doodleCount = n;
  for (int i = 0; i < n; i++) {
    picture(s, i);
    s.doodles[i] = n - i;
    doodleThumb(s.doodle, s.doodleThumbs + i * THUMB_BYTES);
  }
}

static void doodle(UiState& s, int which) {
  s.screen = SCR_DOODLE;
  doodleBuffers(s);
  s.doodleId = 1;
  picture(s, which);
}

// ---- RUNNER, played with the real rules
static void hold(UiState& s, uint8_t keys, int steps, uint8_t pressed = 0) {
  for (int i = 0; i < steps; i++) runnerStep(s.run, keys, i ? 0 : pressed);
}

// A run in progress, standing on whatever is under this column.
static void runner(UiState& s, int col, int row = 0, int settle = 60) {
  s.screen = SCR_RUNNER;
  runnerOpen(s.run);
  hold(s, 0, 1, RK_JUMP);
  s.run.x = (col * RUN_TILE) << 8;
  s.run.y = (row * RUN_TILE) << 8;
  hold(s, 0, settle);
}

// The ES3C28P with its Ra-01 module answering. Without this, touch scenes show the board on its own.
static void ra01(UiState& s) {
  s.hasRadio = true; s.radioOk = true; s.radioName = "SX1278"; s.freqMhz = RA01_FREQ_MHZ;
}

struct Scene { const char* name; void (*setup)(UiState&); bool touchOnly = false; };

static const Scene SCENES[] = {
  {"home", [](UiState& s) { s.screen = SCR_HOME; }},
  {"home_unread", [](UiState& s) { s.screen = SCR_HOME; s.menuSel = 2; s.unread = 2; s.ms = 5600; }},
  {"home_scrolled", [](UiState& s) { s.screen = SCR_HOME; s.menuSel = 7; s.menuTop = 2; }},
  {"home_lowbatt", [](UiState& s) { s.screen = SCR_HOME; s.battPct = 9; s.radioOk = false; s.sdOk = false; }},
  {"boot", [](UiState& s) {
     s.screen = SCR_BOOT; s.ms = 1250;
     const char* tdeck[] = {"DISPLAY", "KEYBOARD", "TRACKBALL", "LORA SX1262", "SD CARD", "BATTERY", "SYSTEM"};
     const char* touch[] = {"DISPLAY", "TOUCH", "LORA SX1278", "SD CARD", "BATTERY", "SYSTEM"};
     uint8_t stT[] = {1, 1, 1, 1, 3, 0, 0}, stP[] = {1, 1, 3, 3, 0, 0};
     const char** bl = s.touchUi ? touch : tdeck;
     uint8_t* st = s.touchUi ? stP : stT;
     s.bootCount = s.touchUi ? 5 : 6;
     for (int i = 0; i < s.bootTotal; i++) { snprintf(s.boot[i].label, sizeof s.boot[i].label, "%s", bl[i]); s.boot[i].status = st[i]; }
   }},
  {"system", [](UiState& s) { s.screen = SCR_SYSTEM; }},
  {"scan", [](UiState& s) { s.screen = SCR_SCAN; nets(s); s.netSel = 1; }},
  {"scan_radar", [](UiState& s) { s.screen = SCR_SCAN; s.scanning = true; s.ms = 7300; }},
  {"comms", [](UiState& s) {
     s.screen = SCR_COMMS; s.ms = 600;
     chat(s, 0, "-- RADIO ONLINE 915.0 MHZ --");
     chat(s, 2, "DECK-11C0: anyone near the main stage?", -78);
     chat(s, 1, "YOU: yeah by the scrap tower");
     chat(s, 2, "DECK-11C0: meet at the water tank in 10", -81);
     chat(s, 2, "DECK-9B22: bring the spare battery pls", -96);
     chat(s, 1, "YOU: copy. on my way");
     snprintf(s.input, sizeof s.input, "anyone got a usb-c cable");
   }},
  {"comms_empty", [](UiState& s) { s.screen = SCR_COMMS; s.ms = 0; }},
  {"tools", [](UiState& s) { s.screen = SCR_TOOLS; }},
  {"notes", [](UiState& s) { s.screen = SCR_NOTES; notes(s); s.noteSel = 1; }},
  {"notes_empty", [](UiState& s) { s.screen = SCR_NOTES; s.notesOk = true; }},
  {"notes_delete", [](UiState& s) { s.screen = SCR_NOTES; notes(s); s.noteSel = 2; s.confirm = !s.touchUi; s.noteTop = s.touchUi ? 2 : 0; }},
  {"notes_error", [](UiState& s) { s.screen = SCR_NOTES; s.confirm = true; }},
  {"note", [](UiState& s) { note(s, NOTE_TEXT); s.kbOpen = false; s.noteLine = 0; }},
  {"note_new", [](UiState& s) { note(s, "", 0); }},
  {"note_typing", [](UiState& s) { note(s, NOTE_TEXT); s.noteDirty = true; s.kbPress = 'g'; s.kbPressMs = s.ms - 50; }, true},
  {"note_numbers", [](UiState& s) { note(s, "channel 7 at 10:45"); s.kbLayer = 1; s.noteCur = 9; }, true},
  {"note_symbols", [](UiState& s) { note(s, "a[0] = 50%"); s.kbLayer = 2; }, true},
  {"note_delete", [](UiState& s) { note(s, "groceries\n\neggs, coffee"); s.kbOpen = false; s.confirm = true; }, true},
  {"doodles", [](UiState& s) { doodles(s, 6); s.doodleSel = 2; }},
  {"doodles_empty", [](UiState& s) { doodles(s, 0); }},
  {"doodles_delete", [](UiState& s) { doodles(s, 14); s.doodleTop = 2; s.doodleSel = 10; s.confirm = true; }},
  {"doodles_full", [](UiState& s) { doodles(s, MAX_DOODLES); }},
  {"doodles_error", [](UiState& s) { s.screen = SCR_DOODLES; s.confirm = true; }},
  {"doodle", [](UiState& s) { doodle(s, 0); doodleKey(s, '3'); s.doodleX = 236; s.doodleY = 60; }},
  {"doodle_new", [](UiState& s) { s.screen = SCR_DOODLE; doodleBuffers(s); }},
  {"doodle_eraser", [](UiState& s) { doodle(s, 1); stroke(s, 'e', 2, {{60, 60}, {130, 110}}); }},
  {"doodle_failed", [](UiState& s) { doodle(s, 2); s.doodleFailed = true; s.doodlePen = true; }},
  {"runner_title", [](UiState& s) { s.screen = SCR_RUNNER; s.run.best = 9470; s.run.fastest = 4391; runnerOpen(s.run); hold(s, 0, 20); }},
  {"runner", [](UiState& s) { runner(s, 24); hold(s, RK_RIGHT, 14); hold(s, RK_RIGHT | RK_JUMP, 17, RK_JUMP); }},
  {"runner_blocks", [](UiState& s) { runner(s, 34, 7, 10); hold(s, RK_JUMP, 34, RK_JUMP); }},
  {"runner_shield", [](UiState& s) { runner(s, 127, 4); s.run.shield = true; s.run.score = 4300; s.run.chips = 21; hold(s, RK_RIGHT, 12); }},
  {"runner_steps", [](UiState& s) { runner(s, 146); hold(s, RK_RIGHT, 60); hold(s, RK_RIGHT | RK_JUMP, 20, RK_JUMP); }},
  {"runner_girders", [](UiState& s) { runner(s, 185, 4); hold(s, 0, 30); hold(s, RK_RIGHT | RK_JUMP, 24, RK_JUMP); }},
  {"runner_hit", [](UiState& s) { runner(s, 118); hold(s, RK_RIGHT, 90); }},
  {"runner_paused", [](UiState& s) { runner(s, 44); runnerBack(s.run); hold(s, 0, 1); }},
  {"runner_clear", [](UiState& s) { runner(s, 208, 2); s.run.score = 5200; s.run.chips = 36; s.run.played = 3904; s.run.vx = 448; hold(s, RK_RIGHT, 12); hold(s, RK_RIGHT | RK_JUMP, 60, RK_JUMP); hold(s, 0, 60); }},
  {"runner_over", [](UiState& s) { runner(s, 60); s.run.lives = 1; s.run.best = 9470; s.run.score = 1900; s.run.timeLeft = 1; hold(s, 0, 140); }},
  {"files", [](UiState& s) { s.screen = SCR_FILES; files(s); s.fileSel = 4; }},
  {"files_nocard", [](UiState& s) { s.screen = SCR_FILES; s.sdOk = false; }},
  {"ra01_home", [](UiState& s) { s.screen = SCR_HOME; ra01(s); s.menuSel = 0; s.unread = 1; s.ms = 5600; }, true},
  {"ra01_system", [](UiState& s) { s.screen = SCR_SYSTEM; ra01(s); }, true},
  {"ra01_comms", [](UiState& s) {
     s.screen = SCR_COMMS; ra01(s);
     chat(s, 0, "-- RADIO ONLINE 433.3 MHZ --");
     chat(s, 1, "YOU: PING");
     chat(s, 2, "DECK-11C0: got your ping, loud and", -78);
     chat(s, 2, "  clear");
     for (int i = 0; i < 9; i++) chat(s, 2, "DECK-9B22: filling the list", -96 - i);
   }, true},
  {"ra01_comms_typing", [](UiState& s) {
     s.screen = SCR_COMMS; ra01(s); s.kbOpen = true; s.ms = 5700;
     chat(s, 0, "-- RADIO ONLINE 433.3 MHZ --");
     chat(s, 2, "DECK-11C0: anyone near the main stage?", -78);
     chat(s, 1, "YOU: yeah by the scrap tower");
     chat(s, 2, "DECK-11C0: water tank in 10", -81);
     snprintf(s.input, sizeof s.input, "on my way");
   }, true},
  {"ra01_comms_empty", [](UiState& s) { s.screen = SCR_COMMS; ra01(s); }, true},
  {"ra01_comms_fail", [](UiState& s) {
     s.screen = SCR_COMMS; ra01(s); s.radioOk = false; chat(s, 0, "-- RADIO INIT FAILED (-16) --");
   }, true},
  {"ra01_tools", [](UiState& s) { s.screen = SCR_TOOLS; ra01(s); }, true},
  {"touchcal", [](UiState& s) { s.screen = SCR_TOUCHCAL; s.calStep = 1; s.ms = 300; }, true},
  {"touchcal_retry", [](UiState& s) { s.screen = SCR_TOUCHCAL; s.calStep = 0; s.calFailed = true; s.ms = 300; }, true},
};

// Each scene is rendered once per board profile. The T-Deck keeps the original file names.
struct Profile { const char* prefix; const char* sheet; void (*apply)(UiState&); };
static const Profile PROFILES[] = {
  {"", "all.png", [](UiState&) {}},
  {"es3c28p_", "all_es3c28p.png", [](UiState& s) {
     s.touchUi = true; s.hasRadio = false; s.radioOk = false; s.radioAddon = true;
     s.boardName = "ES3C28P"; s.bootTotal = 6;
   }},
};

int main(int argc, char** argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: %s OUTDIR [--scale N] [--only NAME]\n", argv[0]);
    return 2;
  }
  const char* out = argv[1];
  int scale = 2;
  const char* only = nullptr;
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
  }
  if (scale < 1) scale = 1;
  crcInit();

  const int n = sizeof SCENES / sizeof SCENES[0];
  const int cols = 3, pad = 8;
  const int rows = (n + cols - 1) / cols;
  const int SW = cols * SCREEN_W + (cols + 1) * pad, SH = rows * SCREEN_H + (rows + 1) * pad;

  static UiState s;
  int written = 0;
  for (const Profile& prof : PROFILES) {
    std::vector<uint8_t> sheet((size_t)SW * SH * 3, 18);
    int cell = 0;                                    // position on this profile's contact sheet
    for (int i = 0; i < n; i++) {
      std::string name = std::string(prof.prefix) + SCENES[i].name;
      if (only && name != only) continue;
      baseline(s);
      prof.apply(s);
      if (SCENES[i].touchOnly && !s.touchUi) continue;
      SCENES[i].setup(s);
      std::vector<uint8_t> rgb = render(s);
      std::string path = std::string(out) + "/" + name + ".png";
      if (!writePng(path.c_str(), scale > 1 ? upscale(rgb, SCREEN_W, SCREEN_H, scale) : rgb,
                    SCREEN_W * scale, SCREEN_H * scale)) return 1;
      printf("%s\n", path.c_str());
      written++;
      int ox = pad + (cell % cols) * (SCREEN_W + pad), oy = pad + (cell / cols) * (SCREEN_H + pad);
      cell++;
      for (int y = 0; y < SCREEN_H; y++)
        memcpy(&sheet[((size_t)(oy + y) * SW + ox) * 3], &rgb[(size_t)y * SCREEN_W * 3], SCREEN_W * 3);
    }
    if (!only) {
      std::string path = std::string(out) + "/" + prof.sheet;
      int usedH = (cell + cols - 1) / cols * (SCREEN_H + pad) + pad;   // profiles have different scene counts
      if (!writePng(path.c_str(), sheet, SW, usedH)) return 1;
      printf("%s\n", path.c_str());
    }
  }
  if (only && !written) { fprintf(stderr, "no scene named %s\n", only); return 1; }
  return 0;
}
