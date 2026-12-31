#include "doodle.h"
#include <stdlib.h>
#include <string.h>

static const int PEN_D[DOODLE_SIZES] = {2, 5, 10};      // diameters in px
static const int ERASER_D[DOODLE_SIZES] = {8, 16, 28};
static const int GLOW_R = 2;                            // composeRow() lights pixels this far from a bright one
static const uint8_t FORMAT = 1;

void DoodleArea::add(int ax0, int ay0, int ax1, int ay1) {
  if (ax0 < 0) ax0 = 0;
  if (ay0 < 0) ay0 = 0;
  if (ax1 > SCREEN_W) ax1 = SCREEN_W;
  if (ay1 > SCREEN_H) ay1 = SCREEN_H;
  if (ax0 >= ax1 || ay0 >= ay1) return;
  if (ax0 < x0) x0 = ax0;
  if (ay0 < y0) y0 = ay0;
  if (ax1 > x1) x1 = ax1;
  if (ay1 > y1) y1 = ay1;
}

// ---- undo: a ring of whole-canvas snapshots
static uint8_t* undoSlot(UiState& s, int i) { return s.doodleUndo + (size_t)(i % DOODLE_UNDO) * DOODLE_BYTES; }

static void snapshot(UiState& s) {
  memcpy(undoSlot(s, s.doodleUndoNext++), s.doodle, DOODLE_BYTES);
  if (s.doodleUndoCount < DOODLE_UNDO) s.doodleUndoCount++;
}

static bool undo(UiState& s) {
  if (!s.doodleUndoCount) return false;
  s.doodleUndoCount--;
  memcpy(s.doodle, undoSlot(s, --s.doodleUndoNext), DOODLE_BYTES);
  return true;
}

// ---- drawing
static void stamp(UiState& s, int cx, int cy, int d, uint8_t c) {
  for (int j = 0; j < d; j++) {
    int y = cy - d / 2 + j, dy = 2 * j - d + 1;
    if ((unsigned)y >= DOODLE_H) continue;
    for (int i = 0; i < d; i++) {
      int x = cx - d / 2 + i, dx = 2 * i - d + 1;
      if ((unsigned)x < DOODLE_W && dx * dx + dy * dy <= d * d) s.doodle[y * DOODLE_W + x] = c;
    }
  }
}

void doodlePenTo(UiState& s, int x, int y, DoodleArea& area) {
  if (!s.doodlePen) {
    snapshot(s);
    s.doodlePen = true;
    s.doodleX = x;
    s.doodleY = y;
  }
  const int d = (s.doodleErase ? ERASER_D : PEN_D)[s.doodleSize % DOODLE_SIZES];
  const uint8_t c = s.doodleErase ? 0 : s.doodleColor;
  int px = s.doodleX, py = s.doodleY;
  const int r = d / 2 + 1 + GLOW_R;
  area.add((px < x ? px : x) - r, (py < y ? py : y) - r, (px > x ? px : x) + r + 1, (py > y ? py : y) + r + 1);

  int dx = abs(x - px), sx = px < x ? 1 : -1;
  int dy = -abs(y - py), sy = py < y ? 1 : -1;
  for (int err = dx + dy;;) {
    stamp(s, px, py, d, c);
    if (px == x && py == y) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; px += sx; }
    if (e2 <= dx) { err += dx; py += sy; }
  }
  s.doodleX = x;
  s.doodleY = y;
}

void doodleCursor(UiState& s, int dx, int dy, DoodleArea& area) {
  int x = s.doodleX + dx, y = s.doodleY + dy;
  x = x < 0 ? 0 : x >= DOODLE_W ? DOODLE_W - 1 : x;
  y = y < 0 ? 0 : y >= DOODLE_H ? DOODLE_H - 1 : y;
  const int r = DOODLE_CURSOR_R + GLOW_R;
  area.add(s.doodleX - r, s.doodleY - r, s.doodleX + r + 1, s.doodleY + r + 1);
  if (s.doodlePen) doodlePenTo(s, x, y, area);
  s.doodleX = x;
  s.doodleY = y;
  area.add(x - r, y - r, x + r + 1, y + r + 1);
}

bool doodleBlank(const UiState& s) {
  for (int i = 0; i < DOODLE_BYTES; i++) if (s.doodle[i]) return false;
  return true;
}

bool doodleKey(UiState& s, char key) {
  if (key >= '1' && key < '1' + DOODLE_COLORS) {
    s.doodleColor = key - '0';
    s.doodleErase = false;
    return false;
  }
  switch (key) {
    case 's': case 'S': s.doodleSize = (s.doodleSize + 1) % DOODLE_SIZES; return false;
    case 'e': case 'E': s.doodleErase = !s.doodleErase; return false;
    case 'u': case 'U': s.doodlePen = false; return undo(s);
    case 'c': case 'C':
      s.doodlePen = false;
      if (doodleBlank(s)) return false;
      snapshot(s);
      memset(s.doodle, 0, DOODLE_BYTES);
      return true;
    default: return false;
  }
}

// ---- thumbnails: the commonest colour of each block, if enough of the block is drawn on
void doodleThumb(const uint8_t* px, uint8_t* out) {
  const int k = DOODLE_W / THUMB_W;
  for (int ty = 0; ty < THUMB_H; ty++)
    for (int tx = 0; tx < THUMB_W; tx++) {
      int count[8] = {}, best = 0;
      for (int y = 0; y < k; y++)
        for (int x = 0; x < k; x++) count[px[(ty * k + y) * DOODLE_W + tx * k + x] & 7]++;
      for (int c = 1; c <= DOODLE_COLORS; c++) if (count[c] > (best ? count[best] : 2)) best = c;
      out[ty * THUMB_W + tx] = best;
    }
}

// ---- file format
size_t doodleEncode(const uint8_t* px, uint8_t* out) {
  size_t n = 0;
  out[n++] = FORMAT;
  for (int i = 0; i < DOODLE_BYTES;) {
    int run = 1;
    while (run < 287 && i + run < DOODLE_BYTES && px[i + run] == px[i]) run++;
    if (run < 32) out[n++] = (run - 1) << 3 | px[i];
    else {
      out[n++] = 31 << 3 | px[i];
      out[n++] = run - 32;
    }
    i += run;
  }
  return n;
}

bool doodleDecode(const uint8_t* in, size_t n, uint8_t* px) {
  memset(px, 0, DOODLE_BYTES);
  if (n < 1 || in[0] != FORMAT) return false;
  int at = 0;
  for (size_t i = 1; i < n; i++) {
    int c = in[i] & 7, run = (in[i] >> 3) + 1;
    if (run == 32) {
      if (++i >= n) return false;
      run += in[i];
    }
    if (c > DOODLE_COLORS || at + run > DOODLE_BYTES) return false;
    memset(px + at, c, run);
    at += run;
  }
  return at == DOODLE_BYTES;
}
