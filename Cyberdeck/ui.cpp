#include "ui.h"
#include "notes.h"
#include "doodle.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

const char* const MENU_LABELS[MENU_COUNT] = {"SYSTEM", "SCAN", "COMMS", "NOTES", "DOODLE", "RUNNER", "TOOLS", "FILES"};
const int16_t CAL_TARGETS[CAL_POINTS][2] = {{32, 32}, {288, 32}, {288, 208}, {32, 208}};

static const int GROUND = 198;   // skyline baseline on the home screen
static const int MENU_Y = 52, MENU_DY = 25;   // home menu: first item's text, and spacing

// ---------------------------------------------------------------- shared bits

static void frame(Canvas& g) { g.roundRect(4, 4, 312, 232, 9, C_MID); }

static void battery(Canvas& g, int xRight, int y, int pct, int scale) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  char buf[8];
  snprintf(buf, sizeof buf, "%d%%", pct);
  bool low = pct <= 15;
  uint16_t line = low ? C_WARN : C_MID, fill = low ? C_WARN : C_BRIGHT;
  int tx = xRight - Canvas::textW(buf, scale);
  int bw = scale == 2 ? 30 : 17, bh = scale == 2 ? 14 : 8;
  int bx = tx - (scale == 2 ? 10 : 6) - bw;
  int by = y + (7 * scale - bh) / 2;
  g.rect(bx, by, bw, bh, line);
  g.fillRect(bx + bw, by + bh / 4, 2, bh - 2 * (bh / 4), line);
  g.fillRect(bx + 2, by + 2, (bw - 4) * pct / 100, bh - 4, fill);
  g.text(tx, y, buf, fill, scale);
}

// Touch boards: the whole header band (y < HEADER_H) is the back button, marked with "<".
static const int HEADER_H = 46;

static void header(Canvas& g, const UiState& s, const char* name, const char* info) {
  g.background();
  frame(g);
  char crumb[40];
  snprintf(crumb, sizeof crumb, "%s /", s.title);
  g.text(18, 13, crumb, C_SOFT, 1);
  int nx = 18;
  if (s.touchUi) { g.text(18, 24, "<", C_MID, 2); nx = 38; }
  g.text(nx, 24, name, C_BRIGHT, 2);
  g.fillRect(16, 43, 288, 2, C_MID);
  battery(g, 304, 13, s.battPct, 1);
  if (info) g.textRight(304, 30, info, C_SOFT, 1);
}

// Touch boards get one tappable button at the right end of the footer on some screens.
static const char* footerButton(const UiState& s) {
  if (!s.touchUi) return nullptr;
  if (s.screen == SCR_SCAN) return "RESCAN";
  if (s.screen == SCR_FILES && !s.sdOk) return "RETRY";
  if (s.screen == SCR_COMMS && s.radioOk) return s.input[0] ? "SEND" : "PING";
  if ((s.screen == SCR_NOTES || s.screen == SCR_DOODLES) && !s.notesOk) return s.confirm ? "SURE?" : "ERASE";
  if (s.screen == SCR_NOTE && s.noteId) return s.confirm ? "SURE?" : "DELETE";
  if (s.screen == SCR_DOODLES && s.doodleSel) return s.confirm ? "SURE?" : "DELETE";   // the highlighted one
  return nullptr;
}
static int footerButtonX(const char* label) { return 304 - (Canvas::textW(label, 1) + 12); }

// hint: keyboard/trackball text; touchHint: what touch boards show instead (nullptr = same).
static void footer(Canvas& g, const UiState& s, const char* hint, const char* touchHint = nullptr) {
  g.text(18, 220, s.touchUi && touchHint ? touchHint : hint, s.confirm ? C_WARN : C_SOFT, 1);
  if (const char* b = footerButton(s)) {
    int bx = footerButtonX(b);
    bool idle = !(s.screen == SCR_SCAN && s.scanning);
    g.rect(bx, 216, Canvas::textW(b, 1) + 12, 16, s.confirm ? C_WARN : idle ? C_MID : C_DIM);
    g.text(bx + 6, 220, b, s.confirm ? C_WARN : idle ? C_BRIGHT : C_DIM, 1);
  }
}

static void scrollbar(Canvas& g, int x, int y, int h, int first, int visible, int total) {
  if (total <= visible) return;
  g.fillRect(x, y, 2, h, C_FAINT);
  int th = h * visible / total;
  if (th < 6) th = 6;
  int ty = y + (h - th) * first / (total - visible);
  g.fillRect(x, ty, 2, th, C_MID);
}

// ---------------------------------------------------------------- on-screen keyboard

struct KbKey { int16_t x, y, w; char code; };
static const int KB_ROW_H = 29, KB_MAX_KEYS = 40;

bool uiKeyboardUp(const UiState& s) {
  return s.touchUi && s.kbOpen && (s.screen == SCR_NOTE || (s.screen == SCR_COMMS && s.hasRadio));
}

// The keys of the current layer, used for both drawing and hit-testing. Keys are 30 px wide (10 per row).
static int kbKeys(const UiState& s, KbKey* out) {
  static const char* const CHARS[3][3] = {
    {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
    {"1234567890", "-/:;()$&@\"", "?!'+*=#"},
    {"[]{}<>|", "%^_~`\\", ""},
  };
  int n = 0, layer = s.kbLayer % 3;
  auto add = [&](int x, int row, int w, char code) {
    out[n++] = {(int16_t)x, (int16_t)(KB_TOP + row * KB_ROW_H), (int16_t)w, code};
  };
  for (int row = 0; row < 3; row++) {
    const char* c = CHARS[layer][row];
    int x = 160 - (int)strlen(c) * 15;
    for (; *c; c++, x += 30) add(x, row, 30, *c);
  }
  add(10, 2, 45, layer == 0 ? KB_HIDE : layer == 1 ? KB_SYMBOLS : KB_NUMBERS);
  add(265, 2, 45, '\b');
  add(10, 3, 45, layer == 0 ? KB_NUMBERS : KB_LETTERS);
  add(55, 3, 30, ',');
  if (s.screen == SCR_NOTE) {                    // the message box on COMMS has no movable cursor
    add(85, 3, 90, ' ');
    add(175, 3, 30, '.');
    add(205, 3, 30, KB_LEFT);
    add(235, 3, 30, KB_RIGHT);
  } else {
    add(85, 3, 150, ' ');
    add(235, 3, 30, '.');
  }
  add(265, 3, 45, '\n');
  return n;
}

static const char* kbLabel(const UiState& s, char code) {
  switch (code) {
    case KB_HIDE:    return "HIDE";
    case KB_LETTERS: return "ABC";
    case KB_NUMBERS: return "123";
    case KB_SYMBOLS: return "[]%";
    case '\b':       return "DEL";
    case ' ':        return "SPACE";
    case '\n':       return s.screen == SCR_COMMS ? "SEND" : "ENTER";
    default:         return nullptr;
  }
}

static void drawKeyboard(Canvas& g, const UiState& s) {
  KbKey keys[KB_MAX_KEYS];
  int n = kbKeys(s, keys);
  bool pressed = s.kbPress && s.ms - s.kbPressMs < 180;
  for (int i = 0; i < n; i++) {
    const KbKey& k = keys[i];
    bool hot = pressed && k.code == s.kbPress;
    uint16_t c = hot ? C_INK : C_BRIGHT;
    int mx = k.x + k.w / 2, my = k.y + KB_ROW_H / 2;
    g.fillRect(k.x + 1, k.y + 1, k.w - 2, KB_ROW_H - 2, hot ? C_HILITE : C_BUILDING);
    g.rect(k.x + 1, k.y + 1, k.w - 2, KB_ROW_H - 2, C_DIM);
    if (const char* label = kbLabel(s, k.code)) g.textCenter(mx, my - 3, label, c, 1);
    else if (k.code == KB_LEFT || k.code == KB_RIGHT) {
      int d = k.code == KB_LEFT ? 1 : -1;        // solid triangle
      for (int j = 0; j < 7; j++) g.vline(mx - 3 * d + j * d, my - j, 2 * j + 1, c);
    } else {
      char t[2] = {k.code, 0};
      g.textCenter(mx, my - 7, t, c, 2);
    }
  }
}

// The key under a point. Past either end of a row, the end key gets it.
static UiHit kbHit(const UiState& s, int x, int y) {
  KbKey keys[KB_MAX_KEYS];
  int n = kbKeys(s, keys), row = (y - KB_TOP) / KB_ROW_H, left = SCREEN_W, right = 0;
  if (row > 3) row = 3;
  const int top = KB_TOP + row * KB_ROW_H;
  for (int i = 0; i < n; i++)
    if (keys[i].y == top) {
      if (keys[i].x < left) left = keys[i].x;
      if (keys[i].x + keys[i].w > right) right = keys[i].x + keys[i].w;
    }
  if (x < left) x = left;
  if (x >= right) x = right - 1;
  for (int i = 0; i < n; i++)
    if (keys[i].y == top && x >= keys[i].x && x < keys[i].x + keys[i].w) return {HIT_KEY, keys[i].code};
  return {HIT_NONE, 0};
}

// ---------------------------------------------------------------- home screen

static void windows(Canvas& g, int x, int top, int w, int bottom, int seed, uint32_t t) {
  for (int wy = top + 4; wy + 2 <= bottom - 3; wy += 5)
    for (int wx = x + 3; wx + 2 <= x + w - 3; wx += 4) {
      uint32_t id = hash32(seed * 7919u + wx * 31u + wy * 131u);
      uint32_t period = 2500 + id % 6000;
      uint32_t slot = (t + id % period) / period;
      bool on = hash32(id ^ (slot * 2654435761u)) % 100 < 42;
      g.fillRect(wx, wy, 2, 2, on ? C_WIN_ON : C_WIN_OFF);
    }
}

static void box(Canvas& g, int x, int top, int w, int bottom, int seed, uint32_t t) {
  g.fillRect(x, top, w, bottom - top, C_BUILDING);
  g.rect(x, top, w, bottom - top + 1, C_MID);
  windows(g, x, top, w, bottom, seed, t);
}

// The Space Needle, in neon. It is two pixels wide at its axis, so every part is mirrored around NEEDLE_X and NEEDLE_X + 1.
static const int NEEDLE_X = 234;

static void needleRow(Canvas& g, int y, int half, uint16_t c) { g.hline(NEEDLE_X - half, y, 2 * half + 2, c); }

static void spaceNeedle(Canvas& g, uint32_t t) {
  const int WAIST = GROUND - 92, NECK = GROUND - 127;   // where the legs come closest, and where they meet the top house

  g.fillRect(NEEDLE_X - 1, NECK, 4, GROUND - NECK, C_BUILDING);   // elevator core

  // legs: wide at the ground, pinched at the waist, flaring out again under the top house
  for (int y = NECK; y < GROUND; y++) {
    int d = y - WAIST;
    int half = d > 0 ? 3 + (d * d * 10 + 4232) / 8464 : 3 + (d * d * 4 + 612) / 1225;
    if (y > WAIST && (GROUND - y) % 13 == 0) needleRow(g, y, half, C_SOFT);   // braces
    g.hline(NEEDLE_X - half - 1, y, 2, C_MID);
    g.hline(NEEDLE_X + 1 + half, y, 2, C_MID);
  }

  // elevator car, riding up and down
  const int travel = GROUND - 5 - NECK;
  int car = (t / 60) % (2 * travel);
  if (car > travel) car = 2 * travel - car;
  g.fillRect(NEEDLE_X, NECK + car, 2, 4, C_WIN_ON);

  // low deck
  needleRow(g, GROUND - 28, 9, C_NEON);
  g.fillRect(NEEDLE_X - 8, GROUND - 27, 18, 3, C_BUILDING);
  needleRow(g, GROUND - 24, 7, C_MID);

  // top house, from the roof down: half-width of each row
  static const uint8_t HALF[] = {2, 3, 5, 8, 11, 13, 13, 13, 21, 21, 17, 17, 17, 17, 14, 11, 8};
  const int rows = sizeof HALF, top = NECK - rows;
  for (int i = 0; i < rows; i++) {
    needleRow(g, top + i, HALF[i], C_MID);
    if (i == 0 || i == rows - 1) continue;
    int in = HALF[i] - 1;                               // fill as far as the narrower neighbour, so slopes have no gaps
    if (HALF[i - 1] < in) in = HALF[i - 1];
    if (HALF[i + 1] < in) in = HALF[i + 1];
    needleRow(g, top + i, in, C_BUILDING);
  }
  for (int x = 1; x < 12; x += 3) {                     // observation deck
    g.fillRect(NEEDLE_X - x, top + 6, 2, 1, C_WIN_ON); g.fillRect(NEEDLE_X + x, top + 6, 2, 1, C_WIN_ON);
  }
  for (int x = -15; x <= 15; x += 3) g.fillRect(NEEDLE_X + x, top + 11, 2, 2, C_WIN_ON);   // restaurant

  // neon halo, with a light running around it: across the front, then out of sight behind
  g.fillRect(NEEDLE_X - 21, top + 8, 44, 2, C_NEON);
  int run = (t / 40) % 100;
  if (run < 42) g.fillRect(NEEDLE_X - 21 + run, top + 8, 3, 2, C_WIN_ON);

  // spire and beacon
  g.fillRect(NEEDLE_X, top - 14, 2, 14, C_MID);
  needleRow(g, top - 5, 2, C_MID);
  g.fillRect(NEEDLE_X, top - 17, 2, 2, (t % 1400) < 650 ? C_ALERT : C_DIM);
}

static void drawSkyline(Canvas& g, const UiState& s) {
  uint32_t t = s.ms;

  // stars
  for (int i = 0; i < 22; i++) {
    uint32_t h = hash32(i * 977u + 13);
    int x = 164 + h % 142, y = 14 + (h >> 8) % 104;
    if ((x - 288) * (x - 288) + (y - 32) * (y - 32) < 22 * 22) continue;   // keep clear of the moon
    uint32_t tw = hash32(h ^ ((t + (h >> 4) % 900) / 900));
    if (tw % 7 == 0) {
      g.px(x, y, C_BRIGHT);
      g.px(x - 1, y, C_SOFT); g.px(x + 1, y, C_SOFT); g.px(x, y - 1, C_SOFT); g.px(x, y + 1, C_SOFT);
    } else {
      g.px(x, y, (h >> 20) & 1 ? C_SOFT : C_DIM);
    }
  }

  // crescent moon
  const int mx = 288, my = 32, r = 13;
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++) {
      if (dx * dx + dy * dy > r * r + r) continue;
      int ex = dx - 7, ey = dy + 4;
      if (ex * ex + ey * ey <= (r - 1) * (r - 1)) continue;
      g.px(mx + dx, my + dy, C_BRIGHT);
    }
  g.fillCircle(mx - 8, my + 3, 1, C_MID);
  g.px(mx - 5, my + 8, C_MID);

  // distant layer
  for (int x = 158, i = 0; x < 308; i++) {
    uint32_t h = hash32(i * 4561u + 7);
    int w = 7 + h % 7, hgt = 18 + (h >> 8) % 46;
    g.dither(x, GROUND - hgt, w, hgt, C_FAINT);
    x += w + 1;
  }

  // foreground buildings, left to right
  box(g, 164, GROUND - 44, 16, GROUND, 1, t);
  g.fillRect(172, GROUND - 48, 5, 4, C_BUILDING); g.rect(172, GROUND - 48, 5, 4, C_MID);   // roof vent

  // stepped tower
  box(g, 182, GROUND - 52, 22, GROUND, 2, t);
  box(g, 185, GROUND - 78, 16, GROUND - 52, 3, t);
  box(g, 188, GROUND - 94, 10, GROUND - 78, 4, t);
  g.vline(193, GROUND - 102, 8, C_MID);

  // block with water tank
  box(g, 206, GROUND - 56, 14, GROUND, 5, t);
  g.vline(209, GROUND - 60, 4, C_MID); g.vline(216, GROUND - 60, 4, C_MID);
  g.fillRect(208, GROUND - 67, 10, 7, C_BUILDING); g.rect(208, GROUND - 67, 10, 7, C_MID);

  spaceNeedle(g, t);

  // domed hall
  box(g, 250, GROUND - 60, 20, GROUND, 8, t);
  {
    int cx = 259, cy = GROUND - 60, rr = 9;
    for (int dy = 0; dy <= rr; dy++) {
      int dx = (int)sqrtf((float)(rr * rr - dy * dy));
      g.hline(cx - dx, cy - dy, 2 * dx + 2, C_BUILDING);
      g.px(cx - dx, cy - dy, C_MID); g.px(cx + dx + 1, cy - dy, C_MID);
      if (dy == rr) g.hline(cx - dx, cy - dy, 2 * dx + 2, C_MID);
    }
    g.vline(259, cy - rr - 5, 5, C_MID); g.vline(260, cy - rr - 5, 5, C_MID);
  }

  // slim tower with antenna
  box(g, 272, GROUND - 100, 16, GROUND, 9, t);
  g.vline(276, GROUND - 116, 16, C_MID);
  g.hline(274, GROUND - 110, 5, C_MID);
  g.fillRect(275, GROUND - 119, 3, 3, C_BRIGHT);

  box(g, 290, GROUND - 46, 16, GROUND, 10, t);

  // neon on the neighbours: a lit crown on the stepped tower, and a blade sign on the slim one that flickers now and then
  g.hline(188, GROUND - 94, 10, C_NEON);
  uint16_t sign = hash32(t / 110) % 23 ? C_NEON : C_DIM;
  g.fillRect(265, GROUND - 95, 7, 25, C_INK);
  g.rect(265, GROUND - 95, 7, 25, sign);
  for (int y = GROUND - 92; y < GROUND - 73; y += 5) {
    g.hline(267, y, 3, sign); g.px(268, y + 1, sign); g.hline(267, y + 2, 3, sign);
  }

  g.hline(156, GROUND, 152, C_MID);
}

static void drawHome(Canvas& g, const UiState& s) {
  g.background();
  frame(g);
  drawSkyline(g, s);

  g.text(18, 18, s.title, C_BRIGHT, 2);
  int tw = Canvas::textW(s.title, 2);
  g.fillRect(16, 38, tw + 14 > 144 ? tw + 14 : 144, 2, C_MID);

  for (int i = s.menuTop; i < s.menuTop + MENU_ROWS && i < MENU_COUNT; i++) {
    int y = MENU_Y + (i - s.menuTop) * MENU_DY;
    bool sel = i == s.menuSel;
    if (sel) g.fillRect(14, y - 4, 136, 22, C_HILITE);
    bool unavailable = i == 2 && !s.hasRadio;   // COMMS on a board without LoRa
    uint16_t c = sel ? C_INK : unavailable ? C_DIM : C_BRIGHT;
    g.text(20, y, ">", c, 2);
    int end = g.text(40, y, MENU_LABELS[i], c, 2);
    if (i == 2 && s.unread > 0 && ((s.ms / 400) & 1))
      g.fillRect(end + 4, y + 4, 6, 6, sel ? C_INK : C_ALERT);
  }
  scrollbar(g, 153, MENU_Y - 4, MENU_ROWS * MENU_DY - 3, s.menuTop, MENU_ROWS, MENU_COUNT);

  char st[48];
  const char* in = s.touchUi ? "TP" : "KB";
  const char* sd = s.sdOk ? "OK" : "--";
  const char* io = s.inputOk ? "OK" : "--";
  if (s.hasRadio) snprintf(st, sizeof st, "RF %s  SD %s  %s %s", s.radioOk ? "OK" : "--", sd, in, io);
  else snprintf(st, sizeof st, "SD %s  %s %s", sd, in, io);
  g.text(18, 211, st, C_SOFT, 1);
  battery(g, 306, 207, s.battPct, 2);
}

// ---------------------------------------------------------------- boot

static void drawBoot(Canvas& g, const UiState& s) {
  g.background();
  frame(g);
  g.textCenter(160, 40, s.title, C_BRIGHT, 3);
  g.fillRect(60, 68, 200, 2, C_MID);
  int done = 0;
  for (int i = 0; i < s.bootCount; i++) {
    const BootLine& b = s.boot[i];
    int y = 86 + i * 15;
    char row[48];
    snprintf(row, sizeof row, "> %s ", b.label);
    int n = (int)strlen(row);
    while (n < 30) row[n++] = '.';
    row[n] = 0;
    g.text(44, y, row, C_SOFT, 1);
    const char* st = b.status == 1 ? "OK" : b.status == 2 ? "FAIL" : b.status == 3 ? "--" : nullptr;
    if (st) {
      g.textRight(276, y, st, b.status == 2 ? C_WARN : b.status == 1 ? C_BRIGHT : C_SOFT, 1);
      done++;
    } else if ((s.ms / 250) & 1) {
      g.fillRect(272, y, 5, 7, C_BRIGHT);
    }
  }
  g.rect(44, 202, 232, 8, C_DIM);
  int total = s.bootTotal > 0 ? s.bootTotal : BOOT_LINES;
  g.fillRect(46, 204, 228 * (done < total ? done : total) / total, 4, C_MID);
}

// ---------------------------------------------------------------- system

static void bar(Canvas& g, int x, int y, int w, float frac) {
  if (frac < 0) frac = 0;
  if (frac > 1) frac = 1;
  g.rect(x, y, w, 6, C_DIM);
  g.fillRect(x + 1, y + 1, (int)((w - 2) * frac), 4, C_MID);
}

static void drawSystem(Canvas& g, const UiState& s) {
  header(g, s, "SYSTEM", "STATUS");
  char v[48];
  int y = 54;
  auto row = [&](const char* label, const char* value, uint16_t c) {
    g.text(20, y, label, C_SOFT, 1);
    g.text(88, y, value, c, 1);
    y += 14;
  };
  row("CHIP", s.chip, C_BRIGHT);
  snprintf(v, sizeof v, "%d CORES @ %d MHZ", s.cores, s.cpuMhz);           row("CPU", v, C_BRIGHT);
  snprintf(v, sizeof v, "%u MB", (unsigned)s.flashMB);                     row("FLASH", v, C_BRIGHT);
  snprintf(v, sizeof v, "%.1f / %.1f MB FREE", s.psramFree / 1048576.0f, s.psramTotal / 1048576.0f);
  bar(g, 236, y, 66, s.psramTotal ? 1.0f - (float)s.psramFree / s.psramTotal : 0);
  row("PSRAM", v, C_BRIGHT);
  snprintf(v, sizeof v, "%u / %u KB FREE", (unsigned)(s.heapFree / 1024), (unsigned)(s.heapTotal / 1024));
  bar(g, 236, y, 66, s.heapTotal ? 1.0f - (float)s.heapFree / s.heapTotal : 0);
  row("HEAP", v, C_BRIGHT);
  unsigned u = s.uptimeS;
  if (u >= 86400) snprintf(v, sizeof v, "%uD %02u:%02u:%02u", u / 86400, u / 3600 % 24, u / 60 % 60, u % 60);
  else snprintf(v, sizeof v, "%02u:%02u:%02u", u / 3600, u / 60 % 60, u % 60);
  row("UPTIME", v, C_BRIGHT);
  snprintf(v, sizeof v, "%.2f V  %d%%", s.battV, s.battPct);               row("BATTERY", v, s.battPct <= 15 ? C_WARN : C_BRIGHT);
  row("MAC", s.mac, C_BRIGHT);
  if (!s.hasRadio) row("RADIO", s.radioAddon ? "NO RA-01 MODULE FOUND" : "NONE ON THIS BOARD", C_SOFT);
  else {
    if (s.radioOk) snprintf(v, sizeof v, "%s ONLINE  %.1f MHZ", s.radioName, s.freqMhz);
    row("RADIO", s.radioOk ? v : "OFFLINE", s.radioOk ? C_BRIGHT : C_WARN);
  }
  row("SD CARD", s.sdOk ? "MOUNTED" : "NOT FOUND", s.sdOk ? C_BRIGHT : C_WARN);
  row(s.touchUi ? "TOUCH" : "KEYBOARD", s.inputOk ? "ONLINE" : "NOT FOUND", s.inputOk ? C_BRIGHT : C_WARN);
  footer(g, s, "< BACK", "TAP < TO GO BACK");
}

// ---------------------------------------------------------------- scan

static void radar(Canvas& g, const UiState& s) {
  const int cx = 160, cy = 122, R = 54;
  g.circle(cx, cy, R, C_DIM);
  g.circle(cx, cy, R * 2 / 3, C_FAINT);
  g.circle(cx, cy, R / 3, C_FAINT);
  g.hline(cx - R, cy, 2 * R + 1, C_FAINT);
  g.vline(cx, cy - R, 2 * R + 1, C_FAINT);
  float a = s.ms * 0.0035f;
  for (int k = 12; k >= 0; k--) {
    float aa = a - k * 0.055f;
    uint16_t c = k == 0 ? C_BRIGHT : k < 4 ? C_MID : k < 8 ? C_SOFT : C_DIM;
    g.line(cx, cy, cx + (int)(cosf(aa) * R), cy + (int)(sinf(aa) * R), c);
  }
  for (int i = 0; i < 5; i++) {   // fading contacts behind the sweep
    uint32_t h = hash32(i * 31337u + 5);
    float ba = (h % 628) / 100.0f, br = 12 + (h >> 10) % (R - 16);
    float d = fmodf(a - ba + 62.8f, 6.2832f);
    if (d < 2.2f) {
      int bx = cx + (int)(cosf(ba) * br), by = cy + (int)(sinf(ba) * br);
      g.fillRect(bx - 1, by - 1, 3, 3, d < 0.8f ? C_BRIGHT : C_SOFT);
    }
  }
  char t[24];
  snprintf(t, sizeof t, "SCANNING%s", &"..."[2 - (s.ms / 350) % 3]);
  g.text(160 - Canvas::textW("SCANNING...", 1) / 2, 186, t, C_SOFT, 1);
}

static void drawScan(Canvas& g, const UiState& s) {
  char info[24];
  if (s.scanning) snprintf(info, sizeof info, "SCANNING");
  else snprintf(info, sizeof info, "%d NETWORKS", s.netCount);
  header(g, s, "SCAN", info);

  if (s.netCount == 0) {
    if (s.scanning) radar(g, s);
    else g.textCenter(160, 120, "NO NETWORKS FOUND", C_SOFT, 1);
    footer(g, s, "CLICK RESCAN   < BACK", "TAP < TO GO BACK");
    return;
  }

  const int y0 = 54, rowH = 15, rows = SCAN_ROWS;
  for (int r = 0; r < rows; r++) {
    int i = s.netScroll + r;
    if (i >= s.netCount) break;
    const NetInfo& n = s.nets[i];
    int y = y0 + r * rowH;
    bool sel = i == s.netSel;
    if (sel) g.fillRect(14, y - 4, 282, 15, C_HILITE);
    uint16_t c = sel ? C_INK : C_BRIGHT, soft = sel ? C_INK : C_SOFT;
    g.text(20, y, n.ssid[0] ? n.ssid : "<HIDDEN>", c, 1, 26);
    char b[12];
    snprintf(b, sizeof b, "CH%d", n.channel);
    g.text(194, y, b, soft, 1);
    snprintf(b, sizeof b, "%d", n.rssi);
    g.textRight(250, y, b, soft, 1);
    int lvl = n.rssi >= -55 ? 4 : n.rssi >= -67 ? 3 : n.rssi >= -75 ? 2 : n.rssi >= -85 ? 1 : 0;
    for (int k = 0; k < 4; k++) {
      int h = 2 + k * 2;
      g.fillRect(258 + k * 4, y + 7 - h, 3, h, k < lvl ? c : (sel ? RGB(0x5BA4CC) : C_DIM));
    }
    if (n.secure) {
      g.rect(281, y, 4, 4, c);
      g.fillRect(280, y + 3, 6, 4, c);
    }
  }
  scrollbar(g, 300, y0 - 4, rows * rowH, s.netScroll, rows, s.netCount);
  footer(g, s, "^v SELECT   CLICK RESCAN   < BACK", "TAP ROW   DRAG TO SCROLL");
}

// ---------------------------------------------------------------- comms

static void drawComms(Canvas& g, const UiState& s) {
  if (!s.hasRadio) {
    header(g, s, "COMMS", "NO RADIO");
    g.textCenter(160, 100, "NO LORA RADIO", C_WARN, 2);
    g.textCenter(160, 128, s.radioAddon ? "NO RA-01 MODULE ANSWERED" : "THIS BOARD CAN'T SEND OR RECEIVE", C_SOFT, 1);
    g.textCenter(160, 142, s.radioAddon ? "IF IT'S FITTED, CHECK WIRING AND RESTART" : "CHAT NEEDS A DECK WITH A LORA RADIO",
                 C_SOFT, 1);
    footer(g, s, "< BACK", "TAP < TO GO BACK");
    return;
  }
  char info[24];
  if (s.radioOk) snprintf(info, sizeof info, "LORA %.1f MHZ", s.freqMhz);
  header(g, s, "COMMS", s.radioOk ? info : "RADIO OFFLINE");

  const bool kb = uiKeyboardUp(s);
  const int y0 = kb ? 52 : 54, rowH = 12, rows = kb ? 3 : 11, boxY = kb ? 93 : 190;
  if (s.chatCount == 0 && !kb) {
    g.textCenter(160, 100, "NO MESSAGES YET", C_SOFT, 1);
    g.textCenter(160, 114, "DECKS ON THE SAME FREQUENCY", C_DIM, 1);
    g.textCenter(160, 126, "SHOW UP HERE", C_DIM, 1);
  }
  int first = s.chatCount > rows ? s.chatCount - rows : 0;
  for (int i = first; i < s.chatCount; i++) {
    const ChatLine& l = s.chat[i];
    int y = y0 + (i - first) * rowH;
    uint16_t c = l.kind == 0 ? C_SOFT : l.kind == 1 ? C_MID : C_BRIGHT;
    g.text(20, y, l.text, c, 1);
    if (l.kind == 2 && l.rssi) {
      char r[8];
      snprintf(r, sizeof r, "%d", l.rssi);
      g.textRight(304, y, r, C_DIM, 1);
    }
  }

  g.rect(14, boxY, 292, 19, C_MID);
  g.text(20, boxY + 6, ">", C_BRIGHT, 1);
  int len = (int)strlen(s.input);
  const char* shown = len > 43 ? s.input + (len - 43) : s.input;
  int x = 30;
  if (len == 0) g.text(30, boxY + 6, s.touchUi && !kb ? "TAP HERE TO TYPE" : "TYPE A MESSAGE", C_DIM, 1);
  else x = g.text(30, boxY + 6, shown, C_BRIGHT, 1);
  if ((kb || !s.touchUi) && ((s.ms / 500) & 1)) g.fillRect(x, boxY + 5, 5, 9, C_BRIGHT);
  if (kb) { drawKeyboard(g, s); return; }

  char f[48], t[48];
  snprintf(f, sizeof f, "ENTER SEND   < BACK   AS %s", s.callsign);
  snprintf(t, sizeof t, "LISTENING AS %s", s.callsign);
  footer(g, s, f, s.radioOk ? t : "TAP < TO GO BACK");
}

// ---------------------------------------------------------------- notes

static const int NOTE_LIST_Y = 58, NOTE_LIST_DY = 22;              // list: first row's text, and spacing
static const int NOTE_X = 18, NOTE_Y = 50, NOTE_DY = 11;           // editor: first character, and line spacing

int uiNoteRows(const UiState& s) { return uiKeyboardUp(s) ? 6 : 14; }

// NOTES and DOODLE share one storage partition, so they fail and get erased together.
static void storageError(Canvas& g, const UiState& s) {
  g.textCenter(160, 100, "STORAGE ERROR", C_WARN, 2);
  g.textCenter(160, 128, "SAVED NOTES AND DOODLES CAN'T BE READ", C_SOFT, 1);
  g.textCenter(160, 142, "TRY A RESTART FIRST. ERASE STARTS OVER", C_SOFT, 1);
  if (s.confirm) footer(g, s, "CLICK AGAIN TO ERASE NOTES AND DOODLES", "TAP AGAIN TO ERASE NOTES AND DOODLES");
  else footer(g, s, "CLICK ERASE   < BACK", "TAP < TO GO BACK");
}

static void drawNotes(Canvas& g, const UiState& s) {
  char info[24];
  snprintf(info, sizeof info, "%d NOTE%s", s.noteCount, s.noteCount == 1 ? "" : "S");
  header(g, s, "NOTES", s.notesOk ? info : "STORAGE");
  if (!s.notesOk) { storageError(g, s); return; }

  for (int r = 0; r < NOTE_ROWS; r++) {
    int i = s.noteTop + r;
    if (i > s.noteCount) break;
    int y = NOTE_LIST_Y + r * NOTE_LIST_DY;
    bool sel = i == s.noteSel;
    if (sel) g.fillRect(14, y - 7, 282, 21, C_HILITE);
    uint16_t c = sel ? C_INK : C_BRIGHT, soft = sel ? C_INK : C_SOFT;
    if (i == 0) {
      bool full = s.noteCount >= MAX_NOTES;
      g.text(20, y, full ? "NOTES ARE FULL. DELETE ONE FIRST" : "+ NEW NOTE", full && !sel ? C_WARN : c, 1);
      continue;
    }
    const NoteInfo& n = s.notes[i - 1];
    g.text(20, y, n.title, c, 1);
    char b[12];
    snprintf(b, sizeof b, "%d", n.size);
    g.textRight(290, y, b, soft, 1);
  }
  scrollbar(g, 300, NOTE_LIST_Y - 7, NOTE_ROWS * NOTE_LIST_DY, s.noteTop, NOTE_ROWS, s.noteCount + 1);
  footer(g, s, s.confirm ? "PRESS D AGAIN TO DELETE THIS NOTE" : "^v SELECT   CLICK OPEN   D DELETE   < BACK",
         s.noteCount ? "TAP A NOTE TO OPEN IT" : "TAP + NEW NOTE TO START");
}

static void drawNote(Canvas& g, const UiState& s) {
  int len = (int)strlen(s.note);
  const bool kb = uiKeyboardUp(s);
  header(g, s, s.noteId ? "NOTE" : "NEW NOTE",
         s.noteFailed ? "SAVE FAILED" : len >= NOTE_MAX ? "NOTE IS FULL" : s.noteDirty ? "EDITING" : s.noteId ? "SAVED" : nullptr);

  int rows = uiNoteRows(s), curLine, curCol, start = 0, end, next;
  noteLocate(s.note, s.noteCur, curLine, curCol);
  for (int i = 0; i < s.noteLine + rows; i++, start = next) {
    next = noteWrap(s.note, start, end);
    if (i >= s.noteLine) g.text(NOTE_X, NOTE_Y + (i - s.noteLine) * NOTE_DY, s.note + start, C_BRIGHT, 1, end - start);
    if (next < 0) break;
  }
  if (len == 0 && !kb) g.text(NOTE_X + 8, NOTE_Y, s.touchUi ? "TAP HERE TO WRITE" : "TYPE TO WRITE", C_DIM, 1);
  if ((kb || !s.touchUi) && ((s.ms / 500) & 1) && curLine >= s.noteLine && curLine < s.noteLine + rows) {
    int cx = NOTE_X + curCol * 6 - 1;             // a bar in the gap before the character
    if (cx > 298) cx = 298;
    g.fillRect(cx, NOTE_Y + (curLine - s.noteLine) * NOTE_DY - 1, 1, 9, C_WIN_ON);
  }
  scrollbar(g, 306, NOTE_Y - 1, rows * NOTE_DY, s.noteLine, rows, noteLines(s.note));
  if (kb) { drawKeyboard(g, s); return; }
  footer(g, s, "^v MOVE   < SAVE AND GO BACK", s.confirm ? "TAP AGAIN TO DELETE THIS NOTE" : "TAP TEXT TO EDIT");
}

// ---------------------------------------------------------------- doodles

static const uint16_t DOODLE_INK[DOODLE_COLORS + 1] = {0, C_BRIGHT, C_MID, C_WARN, C_ALERT};   // [0] = background
static const int GRID_X = 21, GRID_Y = 51, GRID_DX = 93, GRID_DY = 54;   // gallery: first thumbnail, and spacing

static void drawDoodles(Canvas& g, const UiState& s) {
  char info[24];
  snprintf(info, sizeof info, "%d DOODLE%s", s.doodleCount, s.doodleCount == 1 ? "" : "S");
  header(g, s, "DOODLE", s.notesOk ? info : "STORAGE");
  if (!s.notesOk) { storageError(g, s); return; }

  for (int r = 0; r < DOODLE_ROWS * DOODLE_COLS; r++) {
    int i = s.doodleTop * DOODLE_COLS + r;
    if (i > s.doodleCount) break;
    int x = GRID_X + r % DOODLE_COLS * GRID_DX, y = GRID_Y + r / DOODLE_COLS * GRID_DY;
    bool sel = i == s.doodleSel;
    g.fillRect(x, y, THUMB_W, THUMB_H, C_BG_BOT);
    g.rect(x - 1, y - 1, THUMB_W + 2, THUMB_H + 2, sel ? C_HILITE : C_DIM);
    if (sel) g.rect(x - 2, y - 2, THUMB_W + 4, THUMB_H + 4, C_HILITE);
    if (i == 0) {
      bool full = s.doodleCount >= MAX_DOODLES;
      uint16_t c = full ? C_WARN : C_BRIGHT;
      if (full) g.textCenter(x + THUMB_W / 2, y + 16, "FULL", c, 1);
      else {
        g.fillRect(x + THUMB_W / 2 - 7, y + 18, 15, 3, c);
        g.fillRect(x + THUMB_W / 2 - 1, y + 12, 3, 15, c);
      }
      g.textCenter(x + THUMB_W / 2, y + 34, full ? "DELETE ONE" : "NEW", c, 1);
      continue;
    }
    const uint8_t* t = s.doodleThumbs + (i - 1) * THUMB_BYTES;
    for (int ty = 0; ty < THUMB_H; ty++)
      for (int tx = 0; tx < THUMB_W; tx++, t++) if (*t) g.px(x + tx, y + ty, DOODLE_INK[*t]);
  }
  scrollbar(g, 300, GRID_Y - 2, DOODLE_ROWS * GRID_DY, s.doodleTop, DOODLE_ROWS, s.doodleCount / DOODLE_COLS + 1);
  footer(g, s, s.confirm ? "PRESS D AGAIN TO DELETE THIS DOODLE" : "CLICK OPEN   D DELETE   BACKSPACE BACK",
         s.confirm ? "TAP AGAIN TO DELETE THIS DOODLE" : s.doodleCount ? "TAP A DOODLE TO OPEN IT" : "TAP + NEW TO START");
}

// The tool strip. Touching a cell types its key, so both boards go through doodleKey() ('\b' = back).
struct DoodleCell { int16_t x, w; char key; const char* label; };
static const DoodleCell DOODLE_CELLS[] = {
  {0, 36, '\b', nullptr}, {36, 34, '1', nullptr}, {70, 34, '2', nullptr}, {104, 34, '3', nullptr}, {138, 34, '4', nullptr},
  {172, 37, 's', "SIZE"}, {209, 37, 'e', "ERASE"}, {246, 37, 'u', "UNDO"}, {283, 37, 'c', "CLEAR"},
};

static void drawStrip(Canvas& g, const UiState& s, bool blank) {
  const int top = DOODLE_H, iy = top + 14;       // iy: centre line of the icons, above the labels
  g.fillRect(0, top, SCREEN_W, SCREEN_H - top, C_BG_BOT);
  g.hline(0, top, SCREEN_W, C_MID);
  for (const DoodleCell& k : DOODLE_CELLS) {
    const int cx = k.x + k.w / 2;
    if (k.key >= '1' && k.key <= '9') {
      int i = k.key - '0';
      bool sel = i == s.doodleColor && !s.doodleErase;
      g.fillRect(cx - 10, top + 10, 21, 21, DOODLE_INK[i]);
      if (sel) { g.rect(cx - 14, top + 6, 29, 29, C_WIN_ON); g.rect(cx - 13, top + 7, 27, 27, C_WIN_ON); }
      char n[2] = {k.key, 0};
      if (!s.touchUi) g.textCenter(cx + 1, top + 17, n, C_INK, 1);
      continue;
    }
    bool on = k.key == 'e' && s.doodleErase;
    bool off = (k.key == 'u' && !s.doodleUndoCount) || (k.key == 'c' && blank);
    uint16_t c = on ? C_INK : off ? C_DIM : C_BRIGHT;
    if (on) g.fillRect(k.x + 1, top + 3, k.w - 2, 34, C_HILITE);
    if (k.label) g.textCenter(cx, top + 27, k.label, c, 1);
    switch (k.key) {
      case '\b':
        if (s.touchUi) g.text(cx - 5, top + 13, "<", c, 2);
        else {                                   // no touch: the pen's state goes here instead
          g.textCenter(cx, top + 11, "PEN", s.doodlePen ? C_BRIGHT : C_SOFT, 1);
          g.textCenter(cx, top + 22, s.doodlePen ? "DOWN" : "UP", s.doodlePen ? C_BRIGHT : C_SOFT, 1);
        }
        break;
      case 's': {                                // the three sizes, with the current one lit
        static const int R[DOODLE_SIZES] = {1, 3, 5}, DX[DOODLE_SIZES] = {-12, -4, 8};
        for (int i = 0; i < DOODLE_SIZES; i++) g.fillCircle(cx + DX[i], iy, R[i], i == s.doodleSize ? C_BRIGHT : C_DIM);
        break;
      }
      case 'e':                                  // an eraser with its sleeve
        g.rect(cx - 9, iy - 5, 19, 11, c);
        g.fillRect(cx - 2, iy - 5, 12, 11, c);
        break;
      case 'u':                                  // arrow turning back
        for (int j = 0; j < 5; j++) g.vline(cx - 9 + j, iy - 3 - j, 2 * j + 1, c);
        g.fillRect(cx - 4, iy - 4, 9, 2, c);
        g.fillRect(cx + 5, iy - 3, 2, 2, c);
        g.fillRect(cx + 6, iy - 2, 2, 5, c);
        g.fillRect(cx + 5, iy + 3, 2, 2, c);
        g.fillRect(cx - 3, iy + 4, 9, 2, c);
        break;
      case 'c':
        for (int j = 0; j < 2; j++) { g.line(cx - 5 + j, iy - 5, cx + 4 + j, iy + 5, c); g.line(cx + 4 + j, iy - 5, cx - 5 + j, iy + 5, c); }
        break;
    }
  }
}

static void drawDoodle(Canvas& g, const UiState& s) {
  const uint8_t* src = s.doodle;
  bool blank = true;
  for (int y = 0; y < DOODLE_H; y++) {
    const uint16_t bg = g.bgAt(y);
    uint16_t* row = g.fb + y * SCREEN_W;
    for (int x = 0; x < DOODLE_W; x++) {
      uint8_t i = *src++;
      row[x] = i ? DOODLE_INK[i] : bg;
      if (i) blank = false;
    }
  }
  drawStrip(g, s, blank);
  if (!s.touchUi) {
    if (blank && !s.doodlePen) {
      g.textCenter(160, 70, "ROLL TO MOVE   CLICK FOR PEN DOWN / UP", C_SOFT, 1);
      g.textCenter(160, 84, "KEYS 1-4 S E U C   BACKSPACE BACK", C_SOFT, 1);
    }
    for (int d = 4; d <= DOODLE_CURSOR_R; d++) {   // crosshair, open in the middle. Stays off the strip
      const int x = s.doodleX, y = s.doodleY;
      g.px(x - d, y, C_WIN_ON); g.px(x + d, y, C_WIN_ON); g.px(x, y - d, C_WIN_ON);
      if (y + d < DOODLE_H) g.px(x, y + d, C_WIN_ON);
    }
  }
  if (s.doodleFailed) g.textCenter(160, 8, "SAVE FAILED", C_WARN, 1);
}

// ---------------------------------------------------------------- tools

static void drawTools(Canvas& g, const UiState& s) {
  header(g, s, "TOOLS", "DISPLAY");
  const char* names[3] = {"BRIGHTNESS", "SCANLINES", "GLOW"};
  for (int i = 0; i < 3; i++) {
    int y = 62 + i * 32;
    bool sel = i == s.toolSel;
    if (sel) g.fillRect(14, y - 5, 292, 24, C_HILITE);
    uint16_t c = sel ? C_INK : C_BRIGHT;
    g.text(20, y, names[i], c, 2);
    if (i == 0) {
      for (int k = 0; k < 16; k++)
        g.fillRect(190 + k * 7, y, 5, 14, k < s.brightness ? c : (sel ? RGB(0x5BA4CC) : C_DIM));
    } else {
      bool on = i == 1 ? s.scanlines : s.glow;
      g.textRight(302, y, on ? "ON" : "OFF", c, 2);
    }
  }
  char v[48];
  g.hline(16, 160, 288, C_DIM);
  bool four = s.touchUi && s.hasRadio;            // both the touch and the callsign line: tighter spacing
  int y = four ? 167 : 170;
  auto line = [&](const char* text) { g.text(20, y, text, C_SOFT, 1); y += four ? 12 : 14; };
  if (s.touchUi) line("TOUCH      HOLD BOOT KEY TO CALIBRATE");
  if (s.hasRadio || !s.touchUi) { snprintf(v, sizeof v, "CALLSIGN   %s", s.callsign); line(v); }
  if (s.hasRadio) snprintf(v, sizeof v, "RADIO      %.1f MHZ", s.freqMhz);
  else snprintf(v, sizeof v, "RADIO      NONE");
  line(v);
  snprintf(v, sizeof v, "FIRMWARE   CYBERDECK 1.0 / %s", s.boardName);
  line(v);
  footer(g, s, "^v SELECT   CLICK CHANGE   < BACK", "TAP A SETTING TO CHANGE IT");
}

// ---------------------------------------------------------------- files

static void drawFiles(Canvas& g, const UiState& s) {
  char info[32];
  if (s.sdOk) snprintf(info, sizeof info, "%.1f / %.1f GB", s.sdUsedGB, s.sdTotalGB);
  header(g, s, "FILES", s.sdOk ? info : "SD CARD");

  if (!s.sdOk) {
    g.textCenter(160, 104, "NO SD CARD", C_WARN, 2);
    g.textCenter(160, 132, "INSERT A FAT32 MICROSD", C_SOFT, 1);
    g.textCenter(160, 146, s.touchUi ? "THEN TAP RETRY" : "THEN CLICK TO RETRY", C_SOFT, 1);
    footer(g, s, "CLICK RETRY   < BACK", "TAP < TO GO BACK");
    return;
  }

  int plen = (int)strlen(s.path);
  g.text(20, 52, plen > 46 ? s.path + plen - 46 : s.path, C_SOFT, 1);

  const int y0 = 68, rowH = 14, rows = FILE_ROWS;
  if (s.fileCount == 0) g.text(34, y0, "(EMPTY)", C_DIM, 1);
  for (int r = 0; r < rows; r++) {
    int i = s.fileScroll + r;
    if (i >= s.fileCount) break;
    const FileEntry& f = s.files[i];
    int y = y0 + r * rowH;
    bool sel = i == s.fileSel;
    if (sel) g.fillRect(14, y - 4, 282, 14, C_HILITE);
    uint16_t c = sel ? C_INK : C_BRIGHT, soft = sel ? C_INK : C_SOFT;
    if (f.dir) { g.fillRect(20, y + 1, 8, 6, c); g.fillRect(20, y, 3, 1, c); }
    else { g.rect(21, y, 6, 7, c); g.hline(23, y + 2, 2, c); g.hline(23, y + 4, 2, c); }
    g.text(34, y, f.name, c, 1, 34);
    char sz[16];
    if (f.dir) snprintf(sz, sizeof sz, "DIR");
    else if (f.size < 1024) snprintf(sz, sizeof sz, "%uB", (unsigned)f.size);
    else if (f.size < 1048576) snprintf(sz, sizeof sz, "%.1fK", f.size / 1024.0f);
    else snprintf(sz, sizeof sz, "%.1fM", f.size / 1048576.0f);
    g.textRight(292, y, sz, soft, 1);
  }
  scrollbar(g, 300, y0 - 4, rows * rowH, s.fileScroll, rows, s.fileCount);
  footer(g, s, "^v SELECT   CLICK OPEN   < UP", "TAP FOLDER TO OPEN   DRAG TO SCROLL");
}

// ---------------------------------------------------------------- touch calibration

static void drawTouchCal(Canvas& g, const UiState& s) {
  g.background();
  frame(g);
  g.textCenter(160, 92, "TOUCH CALIBRATION", C_BRIGHT, 2);
  if (s.calFailed) g.textCenter(160, 116, "POINTS DIDN'T LINE UP. AGAIN, PLEASE", C_WARN, 1);
  else g.textCenter(160, 116, "TAP THE CENTRE OF EACH CROSSHAIR", C_SOFT, 1);
  char n[16];
  snprintf(n, sizeof n, "%d / %d", s.calStep < CAL_POINTS ? s.calStep + 1 : CAL_POINTS, CAL_POINTS);
  g.textCenter(160, 132, n, C_SOFT, 1);
  g.textCenter(160, 150, "BOOT KEY CANCELS", C_DIM, 1);
  for (int i = 0; i < CAL_POINTS; i++) {
    int x = CAL_TARGETS[i][0], y = CAL_TARGETS[i][1];
    if (i < s.calStep) {                                  // done: small tick mark
      g.fillRect(x - 1, y - 1, 3, 3, C_DIM);
    } else if (i == s.calStep) {                          // current target
      bool on = (s.ms / 300) & 1;
      g.circle(x, y, 9, on ? C_BRIGHT : C_MID);
      g.hline(x - 15, y, 31, C_MID);
      g.vline(x, y - 15, 31, C_MID);
      g.fillRect(x - 1, y - 1, 3, 3, C_BRIGHT);
    }
  }
}

// ----------------------------------------------------------------

void drawScreen(Canvas& g, const UiState& s) {
  switch (s.screen) {
    case SCR_BOOT:   drawBoot(g, s); break;
    case SCR_HOME:   drawHome(g, s); break;
    case SCR_SYSTEM: drawSystem(g, s); break;
    case SCR_SCAN:   drawScan(g, s); break;
    case SCR_COMMS:  drawComms(g, s); break;
    case SCR_NOTES:  drawNotes(g, s); break;
    case SCR_NOTE:   drawNote(g, s); break;
    case SCR_DOODLES: drawDoodles(g, s); break;
    case SCR_DOODLE: drawDoodle(g, s); break;
    case SCR_RUNNER: drawRunner(g, s); break;
    case SCR_TOOLS:  drawTools(g, s); break;
    case SCR_FILES:  drawFiles(g, s); break;
    case SCR_TOUCHCAL: drawTouchCal(g, s); break;
  }
}

bool uiGlow(const UiState& s) { return s.glow && s.screen != SCR_RUNNER; }

// ---------------------------------------------------------------- touch hit areas
// Bands are a little taller than the drawn highlight bars so a fingertip doesn't miss.
// Keep these in step with the layout constants in the draw functions above.

UiHit uiHitTest(const UiState& s, int x, int y) {
  const UiHit none = {HIT_NONE, 0};
  if (s.screen == SCR_BOOT || s.screen == SCR_TOUCHCAL) return none;   // calibration reads raw points
  if (s.screen == SCR_HOME) {                       // bars are 136 px wide, from MENU_Y - 4
    const int top = MENU_Y - 6;
    if (x < 160 && y >= top && y < top + MENU_ROWS * MENU_DY) return {HIT_ITEM, s.menuTop + (y - top) / MENU_DY};
    return none;
  }
  if (s.screen == SCR_DOODLE) {                     // no header; the canvas itself takes pen strokes, not taps
    if (y >= DOODLE_H)
      for (const DoodleCell& k : DOODLE_CELLS) if (x >= k.x && x < k.x + k.w) return {HIT_KEY, k.key};
    return none;
  }
  if (s.screen == SCR_RUNNER) return runnerHit(x, y);
  if (y < HEADER_H) return {HIT_BACK, 0};
  const bool kb = uiKeyboardUp(s);
  if (kb && y >= KB_TOP) return kbHit(s, x, y);
  if (const char* b = footerButton(s))
    if (!kb && y >= 208 && x >= footerButtonX(b) - 8) return {HIT_ACTION, 0};

  switch (s.screen) {
    case SCR_SCAN:                                   // rows at y = 54 + r*15, bar from y-4
      if (s.netCount && y >= 50) {
        int r = (y - 50) / 15, i = s.netScroll + r;
        if (r < SCAN_ROWS && i < s.netCount) return {HIT_ITEM, i};
      }
      break;
    case SCR_FILES:                                  // rows at y = 68 + r*14, bar from y-4
      if (s.sdOk && y >= 64) {
        int r = (y - 64) / 14, i = s.fileScroll + r;
        if (r < FILE_ROWS && i < s.fileCount) return {HIT_ITEM, i};
      }
      break;
    case SCR_TOOLS:                                  // rows at y = 62 + i*32, bar from y-5
      if (y >= 53 && y < 53 + 3 * 32) return {HIT_ITEM, (y - 53) / 32};
      break;
    case SCR_COMMS:                                  // the message box
      if (s.hasRadio && !kb && y >= 182 && y < 214) return {HIT_TEXT, (int)strlen(s.input)};
      break;
    case SCR_NOTES:                                  // bars from y-7
      if (s.notesOk && y >= NOTE_LIST_Y - 7) {
        int r = (y - (NOTE_LIST_Y - 7)) / NOTE_LIST_DY, i = s.noteTop + r;
        if (r < NOTE_ROWS && i <= s.noteCount) return {HIT_ITEM, i};
      }
      break;
    case SCR_DOODLES:                                // cells split the gaps between thumbnails
      if (s.notesOk && x >= GRID_X - 6 && y >= GRID_Y - 2) {
        int c = (x - (GRID_X - 6)) / GRID_DX, r = (y - (GRID_Y - 2)) / GRID_DY;
        int i = (s.doodleTop + r) * DOODLE_COLS + c;
        if (c < DOODLE_COLS && r < DOODLE_ROWS && i <= s.doodleCount) return {HIT_ITEM, i};
      }
      break;
    case SCR_NOTE:
      if (kb || y < 208) {
        int col = (x - NOTE_X + 3) / 6;
        return {HIT_TEXT, notePosAt(s.note, s.noteLine + (y - NOTE_Y + 2) / NOTE_DY, col < 0 ? 0 : col)};
      }
      break;
    default: break;
  }
  return none;
}
