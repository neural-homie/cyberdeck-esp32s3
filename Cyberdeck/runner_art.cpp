// Draws RUNNER: the city, the sprites, the status line, the pad and the title / pause / end panels.
// Runs at 20+ frames a second on the deck, so uiGlow() turns the glow off for this screen.
#include "ui.h"
#include <stdio.h>
#include <string.h>

static const uint16_t FAR_CITY = RGB(0x0E2850), NEAR_CITY = RGB(0x07152C), NEAR_WINDOW = RGB(0x1A3C66);
static const uint16_t BOT_DARK = RGB(0x7A2030), BLOCK_DARK = RGB(0x4A3010);

// ---- sprites, one character per pixel. See ink() for the colours; anything else is clear
static const char* const HEAD[14] = {               // facing right. The jacket (B, M) turns amber with a shield
  "....MMMMMM......",
  "...MBBBBBBM.....",
  "..MBBBBBBBBM....",
  "..MBBKKKKKKK....",
  "..MBKKAAAAAA....",
  "..MBKKAAAWAA....",
  "..MBBKKKKKKK....",
  "...MBBBBBBM.....",
  ".SSMBBBBBBBM....",
  "SDSMBBMBBBBM....",
  "SDSMBBMMMMBBB...",
  "SDSMBBBBBBM.....",
  ".SSMBBBBBBM.....",
  "...MMMMMMMM.....",
};
static const char* const LEGS[4][6] = {
  { "...SSS.SSS......", "...SSS.SSS......", "...SSS.SSS......", "...SSS.SSS......", "...WWW.WWW......", "...WWWWWWWW....." },
  { "...SSSSSSSS.....", "..SSSS.SSSSS....", ".SSSS....SSS....", "WWSS.....SSWW...", "WW........WWW...", "................" },
  { "...SSSSSSS......", "....SSSSS.......", "....SSSSS.......", "...WWSSS........", "...W.SSS........", ".....WWWW......." },
  { "..SSSSSSSSS.....", ".SSSS...SSSS....", "WWSS.....SSWW...", "WW........WW....", "................", "................" },
};
enum { STAND, STRIDE, PASS, LEAP };

static const char* const CRAWLER[FOE_H] = {
  "....RRRRRR......",
  "..RRrrrrrrRR....",
  ".RrrrrrrrrrrR...",
  ".RrWWWrrrrrrR...",
  ".RrWKWrrrrrrR...",
  ".RrWWWrrrrrrR...",
  ".RrrrrrrrrrrR...",
  "RRRRRRRRRRRRRR..",
  "RKSKSKSKSKSKSR..",
  "RSKSKSKSKSKSKR..",
  "RKSKSKSKSKSKSR..",
  ".RRRRRRRRRRRR...",
};
static const char* const DRONE[FOE_H] = {           // the rotors are drawn separately
  "................",
  "..R........R....",
  "..RRRRRRRRRR....",
  ".RrrrrrrrrrrR...",
  "RrrWWWrrrrrrrR..",
  "RrrWKWrrrrrrrR..",
  "RrrWWWrrrrrrrR..",
  ".RrrrrrrrrrrR...",
  "..RRRRRRRRRR....",
  "...R......R.....",
  "..RR......RR....",
  "................",
};
static const char* const SHIELD[SHIELD_W] = {
  "AAAAAAAAAAAA",
  "AaaaaWWaaaaA",
  "AaaaaWWaaaaA",
  "AaaaaWWaaaaA",
  "AaWWWWWWWWaA",
  "AaWWWWWWWWaA",
  "AaaaaWWaaaaA",
  ".AaaaWWaaaA.",
  ".AaaaWWaaaA.",
  "..AaaaaaaA..",
  "...AaaaaA...",
  "....AAAA....",
};
static const char* const CHIP[9] = {
  "..W.W.W..",
  ".BBBBBBB.",
  "WBKKKKKBW",
  ".BKKKKKB.",
  "WBKKBKKBW",
  ".BKKKKKB.",
  "WBKKKKKBW",
  ".BBBBBBB.",
  "..W.W.W..",
};
static const char* const FACE[7] = {                // lives counter
  ".MMMMMM.",
  "MBBBBBBM",
  "MBBAAAAA",
  "MBBAAAAA",
  "MBBBBBBM",
  "MBBBBBBM",
  ".MMMMMM.",
};

static uint16_t ink(char c, bool shield) {
  switch (c) {
    case 'W': return C_WIN_ON;
    case 'B': return shield ? C_WARN : C_BRIGHT;
    case 'M': return shield ? RGB(0xC87A20) : C_MID;
    case 'S': return C_SOFT;
    case 'D': return C_DIM;
    case 'K': return C_INK;
    case 'A': return C_WARN;
    case 'a': return BLOCK_DARK;
    case 'R': return C_ALERT;
    default:  return BOT_DARK;                      // 'r'
  }
}

static void sprite(Canvas& g, int x, int y, const char* const* rows, int h, bool flipX = false, bool flipY = false,
                   bool shield = false) {
  const int w = (int)strlen(rows[0]);
  for (int j = 0; j < h; j++) {
    const char* row = rows[flipY ? h - 1 - j : j];
    for (int i = 0; i < w; i++) {
      const char c = row[flipX ? w - 1 - i : i];
      if (c != '.') g.px(x + i, y + j, ink(c, shield));
    }
  }
}

// ---- the city behind the roofs: two rows of buildings that scroll slower than the level
static void drawCity(Canvas& g, int cam, uint32_t clock) {
  int16_t farTop[SCREEN_W], nearTop[SCREEN_W];
  auto skyline = [](int16_t* top, int from, int slot, int seed, int low, int range) {
    for (int x = 0; x < SCREEN_W; x++) {
      const int at = from + x, n = at / slot;
      const uint32_t h = hash32(n * 977u + seed);
      const bool gap = at % slot >= slot - (int)(h >> 16) % 6;
      top[x] = RUN_H - (gap ? low / 2 : low + (int)(h % range));
    }
  };
  skyline(farTop, cam / 6, 27, 5, 58, 62);
  skyline(nearTop, cam / 3, 38, 91, 26, 52);
  for (int y = 0; y < RUN_H; y++) {
    const uint16_t bg = g.bgAt(y + RUN_TOP);
    uint16_t* row = g.fb + (y + RUN_TOP) * SCREEN_W;
    for (int x = 0; x < SCREEN_W; x++) row[x] = y >= nearTop[x] ? NEAR_CITY : y >= farTop[x] ? FAR_CITY : bg;
  }
  for (int i = 0; i < 26; i++) {                    // stars
    const uint32_t h = hash32(i * 977u + 13);
    const int x = h % SCREEN_W, y = 4 + (h >> 10) % 90;
    if (y < farTop[x]) g.px(x, y + RUN_TOP, hash32(h ^ (clock / 50 + i)) % 5 ? C_DIM : C_MID);
  }
  const int first = cam / 3;                        // a few windows in the nearer row
  for (int wx = first / 6 * 6; wx < first + SCREEN_W; wx += 6)
    for (int wy = RUN_H - 74; wy < RUN_H; wy += 9) {
      const int x = wx - first;
      if (x < 1 || x > SCREEN_W - 3 || hash32(wx * 31u + wy * 7919u) % 100 > 14) continue;
      if (wy > nearTop[x] + 3 && wy > nearTop[x + 2] + 3) g.fillRect(x, wy + RUN_TOP, 2, 3, NEAR_WINDOW);
    }
}

// ---- the level
static void drawTile(Canvas& g, const Runner& r, int col, int row, int x, int y) {
  const char t = r.tiles[row][col];
  auto same = [&](int dc, int dr) {
    const int c = col + dc, w = row + dr;
    return c < 0 || c >= RUN_COLS || w >= RUN_ROWS || (w >= 0 && r.tiles[w][c] == t);
  };
  const int T = RUN_TILE;
  switch (t) {
    case 'X':
      g.fillRect(x, y, T, T, C_BUILDING);
      for (int i = 0; i < 2; i++) {
        const uint32_t h = hash32(col * 131u + row * 7919u + i * 31u);
        g.fillRect(x + 3 + i * 7, y + 6, 3, 5, h % 100 < 18 ? C_SOFT : C_WIN_OFF);
      }
      if (!same(0, -1)) { g.fillRect(x, y, T, 2, C_BRIGHT); g.fillRect(x, y + 2, T, 1, C_DIM); }
      if (!same(-1, 0)) g.vline(x, y, T, C_MID);
      if (!same(1, 0)) g.vline(x + T - 1, y, T, C_MID);
      break;
    case 'V':
      g.fillRect(x, y, T, T, C_FAINT);
      for (int j = 4; j < T; j += 4) g.hline(x + 2, y + j, T - 4, C_SOFT);
      if (!same(0, -1)) g.fillRect(x, y, T, 2, C_BRIGHT);
      if (!same(-1, 0)) g.vline(x, y, T, C_MID);
      if (!same(1, 0)) g.vline(x + T - 1, y, T, C_MID);
      break;
    case '#':
      g.fillRect(x, y, T, T, C_FAINT);
      g.line(x + 2, y + 2, x + T - 3, y + T - 3, C_DIM);
      g.line(x + T - 3, y + 2, x + 2, y + T - 3, C_DIM);
      g.rect(x, y, T, T, C_MID);
      break;
    case '=':
      g.fillRect(x, y, T, 2, C_BRIGHT);
      g.line(x, y + 2, x + 7, y + 6, C_SOFT);
      g.line(x + 8, y + 6, x + 15, y + 2, C_SOFT);
      g.hline(x, y + 7, T, C_MID);
      break;
    case '?':
    case '!': {
      const bool lit = r.clock / 12 % 5 == 0;
      g.fillRect(x, y, T, T, BLOCK_DARK);
      g.rect(x, y, T, T, lit ? C_WIN_ON : C_WARN);
      g.rect(x + 5, y + 5, 6, 6, C_WARN);           // a chip under glass
      g.fillRect(x + 7, y + 7, 2, 2, C_WARN);
      for (int i = 0; i < 2; i++) {
        g.hline(x + 3, y + 6 + i * 3, 2, C_WARN); g.hline(x + 11, y + 6 + i * 3, 2, C_WARN);
        g.vline(x + 6 + i * 3, y + 3, 2, C_WARN); g.vline(x + 6 + i * 3, y + 11, 2, C_WARN);
      }
      break;
    }
    case 'U':
      g.fillRect(x, y, T, T, C_FAINT);              // empty, but still solid
      g.rect(x, y, T, T, C_SOFT);
      g.rect(x + 5, y + 5, 6, 6, C_DIM);
      break;
    case '^': {
      const uint32_t beat = r.clock / 5;
      g.fillRect(x, y + 13, T, 3, C_DIM);
      if (!same(-1, 0)) g.fillRect(x, y + 5, 2, 11, C_SOFT);
      if (!same(1, 0)) g.fillRect(x + T - 2, y + 5, 2, 11, C_SOFT);
      int py = y + 9;
      for (int i = 0; i < T; i += 4) {
        const int ny = y + 7 + (int)(hash32(beat * 31 + col * 8 + i) % 6);
        g.line(x + i, py, x + i + 3, ny, (beat + i / 4) % 3 ? C_WARN : C_WIN_ON);
        py = ny;
      }
      break;
    }
    case 'o':
      sprite(g, x + 3, y + 3 + ((r.clock / 14 + col) % 4 == 0 ? -1 : 0), CHIP, 9);
      break;
    case 'G':
      g.fillRect(x + 7, y, 2, T, C_BRIGHT);
      g.hline(x + 4, y + 4, 8, C_MID);
      g.hline(x + 4, y + 12, 8, C_MID);
      g.line(x + 4, y + 12, x + 11, y + 4, C_SOFT);
      if (!same(0, -1)) {                           // the top: a beacon, and waves once it is reached
        g.fillRect(x + 6, y - 5, 4, 4, r.state == RS_CLEAR || r.clock % 80 < 40 ? C_ALERT : C_DIM);
        if (r.state == RS_CLEAR)
          for (int i = 0; i < 3; i++) g.circle(x + 8, y - 3, 4 + (int)((r.tick + i * 20) % 60) / 2, i ? C_MID : C_BRIGHT);
      }
      break;
    default: break;
  }
}

static void drawFoe(Canvas& g, const Runner& r, const RunFoe& f, int cam) {
  const int x = (f.x >> 8) - cam, y = (f.y >> 8) + RUN_TOP;
  if (f.gone == 1 || x < -20 || x > SCREEN_W) return;
  if (f.gone) {                                     // flat, with sparks flying off
    const int age = 24 - f.gone;
    if (f.gone > 8 || f.gone & 2) g.fillRect(x, y + FOE_H - 4, FOE_W, 4, C_ALERT);
    for (int i = -1; i <= 1; i += 2) {
      g.fillRect(x + 6 + i * (4 + age / 2), y + 4 - age / 3, 2, 2, C_WARN);
      g.fillRect(x + 6 + i * (2 + age / 3), y - age / 2, 2, 2, C_WIN_ON);
    }
    return;
  }
  // sprites look left and are 14 px wide in a 16 px row
  const int ox = f.left ? 0 : -2;
  if (f.kind == RF_CRAWLER) {
    sprite(g, x + ox, y, CRAWLER, FOE_H, !f.left);
    return;
  }
  sprite(g, x + ox, y, DRONE, FOE_H, !f.left);
  const int blade = r.clock / 3 % 2 ? 6 : 2;
  g.hline(x + 3 - blade / 2 - 1, y, blade + 2, C_BRIGHT);
  g.hline(x + 10 - blade / 2 - 1, y, blade + 2, C_BRIGHT);
}

static void drawPlayer(Canvas& g, const Runner& r, int cam) {
  if (r.safe && r.safe / 4 % 2) return;             // blinks after a hit
  // the 16 px sprite has its body in columns 3-12, and one row more than the hitbox
  const int x = (r.x >> 8) - cam - 3, y = (r.y >> 8) + RUN_TOP - 1;
  if (r.state == RS_HIT) {
    sprite(g, x, y, LEGS[LEAP], 6, r.faceLeft, true);
    sprite(g, x, y + 6, HEAD, 14, r.faceLeft, true);
    return;
  }
  int pose = STAND, bob = 0;
  if (!r.onRoof) pose = LEAP;
  else if (r.vx) {
    const int step = (r.x >> 8) / 9 % 2;            // legs follow the distance, so the feet don't slide
    pose = step ? STRIDE : PASS;
    bob = step ? 0 : -1;
  }
  sprite(g, x, y + bob, HEAD, 14, r.faceLeft, false, r.shield);
  sprite(g, x, y + 14 + (pose == STAND || pose == LEAP ? 0 : bob), LEGS[pose], 6, r.faceLeft);
}

// ---- status line, pad, panels
static void drawStatus(Canvas& g, const UiState& s) {
  const Runner& r = s.run;
  g.fillRect(0, 0, SCREEN_W, RUN_TOP, C_BG_BOT);
  g.hline(0, RUN_TOP - 1, SCREEN_W, C_DIM);
  char t[24];
  if (s.touchUi) g.text(6, 4, "<", C_BRIGHT, 1);
  snprintf(t, sizeof t, "SCORE %05d", r.score);
  g.text(20, 4, t, C_BRIGHT, 1);
  sprite(g, 108, 3, CHIP, 9);
  snprintf(t, sizeof t, "%d/%d", r.chips, r.chipsTotal);
  g.text(121, 4, t, C_BRIGHT, 1);
  for (int i = 0; i < r.lives; i++) sprite(g, 170 + i * 11, 4, FACE, 7);
  if (r.shield) g.text(210, 4, "SHIELD", C_WARN, 1);
  const int left = (r.timeLeft + RUN_HZ - 1) / RUN_HZ;
  snprintf(t, sizeof t, "TIME %3d", left);
  g.textRight(314, 4, t, left <= 20 ? C_WARN : C_BRIGHT, 1);
}

struct PadButton { int16_t x, w; uint8_t key; };
static const PadButton PAD[] = {{4, 74, RK_LEFT}, {82, 74, RK_RIGHT}, {164, 152, RK_JUMP}};

static void drawPad(Canvas& g, const UiState& s) {
  g.fillRect(0, RUN_PAD_Y, SCREEN_W, SCREEN_H - RUN_PAD_Y, C_BG_BOT);
  g.hline(0, RUN_PAD_Y, SCREEN_W, C_DIM);
  if (!s.touchUi) {
    g.textCenter(160, RUN_PAD_Y + 13, "A D OR ROLL: RUN   S: STOP", C_SOFT, 1);
    g.textCenter(160, RUN_PAD_Y + 28, "SPACE OR CLICK: JUMP   BACKSPACE: PAUSE", C_SOFT, 1);
    return;
  }
  for (const PadButton& b : PAD) {
    const bool on = s.run.keys & b.key;
    const int y = RUN_PAD_Y + 4, h = SCREEN_H - y - 4, cx = b.x + b.w / 2, cy = y + h / 2;
    const uint16_t c = on ? C_INK : C_BRIGHT;
    g.fillRect(b.x, y, b.w, h, on ? C_HILITE : C_BUILDING);
    g.rect(b.x, y, b.w, h, C_MID);
    if (b.key == RK_JUMP) { g.textCenter(cx, cy - 7, "JUMP", c, 2); continue; }
    const int d = b.key == RK_LEFT ? 1 : -1;        // solid triangle
    for (int j = 0; j < 12; j++) g.vline(cx - 6 * d + j * d, cy - j, 2 * j + 1, c);
  }
}

// What part of the screen does what. The whole height of the play area belongs to the keys below it, so a thumb
// that slides up keeps working.
UiHit runnerHit(int x, int y) {
  if (y < 40) return {x < 80 ? HIT_BACK : HIT_NONE, 0};
  return {HIT_KEY, x < 80 ? RK_LEFT : x < 160 ? RK_RIGHT : RK_JUMP};
}

static void clockText(char* out, size_t n, uint32_t steps) {
  snprintf(out, n, "%lu:%02lu.%lu", (unsigned long)(steps / RUN_HZ / 60), (unsigned long)(steps / RUN_HZ % 60),
           (unsigned long)(steps % RUN_HZ * 10 / RUN_HZ));
}

static void panel(Canvas& g, int y, int h) {
  g.fillRect(40, y, 240, h, C_BG_BOT);
  g.roundRect(39, y - 1, 242, h + 2, 5, C_MID);
}

// "TAP TO ..." or "SPACE TO ...", blinking
static void prompt(Canvas& g, const UiState& s, int y, const char* what) {
  if (s.run.tick / 32 % 4 == 3) return;
  char t[40];
  snprintf(t, sizeof t, "%s %s", s.touchUi ? "TAP" : "PRESS SPACE", what);
  g.textCenter(160, y, t, C_BRIGHT, 1);
}

static void drawPanels(Canvas& g, const UiState& s) {
  const Runner& r = s.run;
  char t[48], c[16];
  if (r.state == RS_TITLE) {
    panel(g, 34, 104);
    g.textCenter(160, 42, "RUNNER", C_BRIGHT, 3);
    g.fillRect(60, 68, 200, 2, C_MID);
    g.textCenter(160, 77, "GRAB CHIPS AND STOMP BOTS", C_SOFT, 1);
    g.textCenter(160, 89, "REACH THE ANTENNA", C_SOFT, 1);
    if (r.best) {
      if (r.fastest) { clockText(c, sizeof c, r.fastest); snprintf(t, sizeof t, "BEST %05lu   FASTEST %s", (unsigned long)r.best, c); }
      else snprintf(t, sizeof t, "BEST %05lu", (unsigned long)r.best);
      g.textCenter(160, 106, t, C_WARN, 1);
    }
    prompt(g, s, 123, "TO START");
  } else if (r.state == RS_PAUSED) {
    panel(g, 62, 58);
    g.textCenter(160, 70, "PAUSED", C_BRIGHT, 2);
    g.textCenter(160, 92, s.touchUi ? "< AGAIN TO QUIT" : "BACKSPACE AGAIN TO QUIT", C_SOFT, 1);
    prompt(g, s, 106, "TO GO ON");
  } else if (r.state == RS_OVER) {
    panel(g, 50, 82);
    g.textCenter(160, 59, "SIGNAL LOST", C_ALERT, 2);
    snprintf(t, sizeof t, "SCORE %05d", r.score);
    g.textCenter(160, 83, t, C_BRIGHT, 1);
    if (r.newBest) snprintf(t, sizeof t, "NEW BEST SCORE");
    else snprintf(t, sizeof t, "BEST %05lu", (unsigned long)r.best);
    g.textCenter(160, 97, t, r.newBest ? C_WARN : C_SOFT, 1);
    if (r.tick > 45) prompt(g, s, 116, "TO TRY AGAIN");
  } else if (r.state == RS_CLEAR && r.tick > 40) {
    panel(g, 26, 134);
    g.textCenter(160, 34, "UPLINK ESTABLISHED", C_BRIGHT, 2);
    clockText(c, sizeof c, r.played);
    const struct { const char* name; int points; } line[] = {
      {"ANTENNA HEIGHT", r.bonusHeight}, {"TIME LEFT", r.bonusTime}, {"LIVES LEFT", r.bonusLives}};
    int y = 57;
    for (const auto& l : line) {
      g.text(66, y, l.name, C_SOFT, 1);
      snprintf(t, sizeof t, "+%d", l.points);
      g.textRight(254, y, t, C_SOFT, 1);
      y += 12;
    }
    g.hline(66, y, 188, C_DIM);
    g.text(66, y + 7, "SCORE", C_BRIGHT, 1);
    snprintf(t, sizeof t, "%05d", r.score);
    g.textRight(254, y + 7, t, C_BRIGHT, 1);
    g.text(66, y + 19, "CLEAR TIME", C_BRIGHT, 1);
    g.textRight(254, y + 19, c, C_BRIGHT, 1);
    if (r.newBest) snprintf(t, sizeof t, "NEW BEST SCORE");
    else snprintf(t, sizeof t, "BEST %05lu", (unsigned long)r.best);
    g.textCenter(160, y + 35, t, r.newBest ? C_WARN : C_SOFT, 1);
    if (r.tick > 45) prompt(g, s, 146, "TO PLAY AGAIN");
  }
}

void drawRunner(Canvas& g, const UiState& s) {
  const Runner& r = s.run;
  const int cam = runnerCam(r);
  drawCity(g, cam, r.clock);
  const int shieldX = (r.itemX >> 8) - cam, shieldY = (r.itemY >> 8) + RUN_TOP;
  if (r.item && r.item <= RUN_TILE) sprite(g, shieldX, shieldY, SHIELD, SHIELD_W);     // still behind its block
  for (int row = 0; row < RUN_ROWS; row++)
    for (int col = cam / RUN_TILE; col <= (cam + SCREEN_W - 1) / RUN_TILE && col < RUN_COLS; col++) {
      if (r.tiles[row][col] == '.') continue;
      const bool bumped = r.bump && r.bumpCol == col && r.bumpRow == row;
      drawTile(g, r, col, row, col * RUN_TILE - cam, row * RUN_TILE + RUN_TOP - (bumped ? (r.bump > 4 ? 8 - r.bump : r.bump) : 0));
    }
  if (r.item > RUN_TILE) sprite(g, shieldX, shieldY, SHIELD, SHIELD_W);
  for (int i = 0; i < r.foeCount; i++) drawFoe(g, r, r.foes[i], cam);
  drawPlayer(g, r, cam);
  for (const RunPop& p : r.pops)
    if (p.age) {
      char t[8];
      snprintf(t, sizeof t, "+%u", p.points);
      g.text(p.x - cam, p.y + RUN_TOP - p.age / 3, t, C_WARN, 1);
    }
  drawPanels(g, s);
  drawStatus(g, s);                                 // these two last: they cover what sticks out of the play area
  drawPad(g, s);
}
