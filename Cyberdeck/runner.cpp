#include "runner.h"
#include <string.h>

// ---- the level, in blocks of 20 columns (one screen each), left to right
//   X building   # crate   V roof vent   = girder (can be jumped through from below)
//   ? block with a chip   ! block with a shield   U used block   o chip   ^ live wires (they hurt)
//   c crawler bot   d drone going up and down   h drone going side to side
//   S start (row above a roof)   G antenna, the goal
// A full jump clears 4 rows, and a running one 4 columns on the flat.
static const int CHUNK = 20;
static const char LEVEL[RUN_COLS / CHUNK][RUN_ROWS][CHUNK + 1] = {
  { "....................",     // run, jump, first bot
    "....................",
    "....................",
    "....................",
    "....................",
    "...........?..?.....",
    "....................",
    "......ooo...........",
    ".S................c.",
    "XXXXXXXXXXXXXXXXXXXX",
    "XXXXXXXXXXXXXXXXXXXX" },
  { "....................",     // first gap, first shield
    "....................",
    "....................",
    "....................",
    "......o.............",
    ".....o.o.....#!#....",
    "....................",
    "....................",
    "................c...",
    "XXXXX...XXXXXXXXXXXX",
    "XXXXX...XXXXXXXXXXXX" },
  { "....................",     // vents
    "....................",
    "....................",
    "....................",
    "....................",
    "..............oo....",
    "......oo............",
    "..............VV....",
    "......VV..c...VV..c.",
    "XXXXXXXXXXXXXXXXXXXX",
    "XXXXXXXXXXXXXXXXXXXX" },
  { "....................",     // up to a higher roof
    "....................",
    "....................",
    "...........?.?......",
    "....................",
    "....................",
    "................c...",
    ".........XXXXXXXXXXX",
    ".........XXXXXXXXXXX",
    "XXXXXX...XXXXXXXXXXX",
    "XXXXXX...XXXXXXXXXXX" },
  { "....................",     // girders
    "....................",
    "....................",
    "...........ooo......",
    "...........===......",
    "......ooo...........",
    "......===......oo...",
    "XXXX...........==...",
    "XXXX..............XX",
    "XXXX..............XX",
    "XXXX..............XX" },
  { "....................",     // drones
    "....................",
    "....................",
    "....................",
    "....................",
    "........d......?.?..",
    "....................",
    "....................",
    "XXXXXXX......h......",
    "XXXXXXX...XXXXXXXXXX",
    "XXXXXXX...XXXXXXXXXX" },
  { "....................",     // live wires
    "....................",
    "....................",
    "....................",
    "............ooo.....",
    "......o.............",
    "....................",
    "....................",
    ".....^^^...#^^^#..c.",
    "XXXXXXXXXXXXXXXXXXXX",
    "XXXXXXXXXXXXXXXXXXXX" },
  { "....................",     // up the steps and a long drop
    "....................",
    "....................",
    "...........oo.......",
    "....................",
    "............c...o...",
    "..........XXXX..o...",
    ".......XXXXXXX..o...",
    "....XXXXXXXXXX..o...",
    "XXXXXXXXXXXXXX..XXXX",
    "XXXXXXXXXXXXXX..XXXX" },
  { "....................",     // second shield before the hard part
    "....................",
    "....................",
    "....................",
    "..............oo....",
    "....#!#.............",
    "....................",
    "..............VV....",
    "...........c..VV.c..",
    "XXXXXXXXXXXXXXXXXXXX",
    "XXXXXXXXXXXXXXXXXXXX" },
  { "....................",     // girders and drones over a wide gap
    "....................",
    "....................",
    "....................",
    ".......d.oo.d.......",
    ".....oo......oo.....",
    "........===.........",
    ".....==......==.....",
    "....................",
    "XXX..............XXX",
    "XXX..............XXX" },
  { "....................",     // the antenna
    "....................",
    "....................",
    "................G...",
    "................G...",
    "........##......G...",
    ".......###......G...",
    "......####......G...",
    ".c...#####......G...",
    "XXXXXXXXXXXXXXXXXXXX",
    "XXXXXXXXXXXXXXXXXXXX" },
};

// ---- tuning, in 1/256 px per step (and per step again)
static const int MAX_RUN = 448, ACCEL = 28, TURN = 56, FRICTION = 40;
static const int JUMP = 1510, RISE = 64;          // RISE: gravity while going up with the key held
static const int CUT = 170, FALL = 110;           // CUT: going up with the key let go, for short hops
static const int MAX_FALL = 1400;                 // under a tile per step, so nothing is skipped
static const int BOUNCE = 1200, HIGH_BOUNCE = 1350;   // off a bot; the high one with the jump key held
static const int CRAWL = 128, SLIDE = 160;        // bots, shields
static const int COYOTE = 5, BUFFER = 8;          // steps
static const int SAFE_STEPS = 90, WRECK_STEPS = 24, POP_STEPS = 40;
static const int HIT_STEPS = 75, KEYS_AFTER = 45; // KEYS_AFTER: an end screen ignores keys for this long
static const int CHIP_POINTS = 100, FOE_POINTS = 200, HEIGHT_POINTS = 200, LIFE_POINTS = 1000, SECOND_POINTS = 10;

static int tileOf(int px) { return px >> 4; }     // px -> column or row; rounds down below 0 too
static int px(int32_t v) { return v >> 8; }

static char tileAt(const Runner& r, int col, int row) {
  if (row < 0 || row >= RUN_ROWS || col < 0 || col >= RUN_COLS) return '.';
  return r.tiles[row][col];
}

static bool solid(const Runner& r, int col, int row) {
  if (col < 0 || col >= RUN_COLS) return true;    // walls at both ends of the level
  const char t = tileAt(r, col, row);
  return t == 'X' || t == '#' || t == 'V' || t == '?' || t == '!' || t == 'U';
}

// ---- starting
static char levelAt(int row, int col) { return LEVEL[col / CHUNK][row][col % CHUNK]; }

static void setState(Runner& r, RunState s) { r.state = s; r.tick = 0; }

// Puts the player and the bots back at their places. Chips stay collected and used blocks stay used, except that
// blocks with a shield fill up again.
static void beginLife(Runner& r, bool firstLife) {
  int n = 0;
  for (int col = 0; col < RUN_COLS; col++)
    for (int row = 0; row < RUN_ROWS; row++) {
      const char t = levelAt(row, col);
      const bool foe = t == 'c' || t == 'd' || t == 'h';
      if (foe && n < RUN_MAX_FOES) {
        RunFoe& f = r.foes[n++];
        f.homeX = col * RUN_TILE + 1;
        f.homeY = row * RUN_TILE + (t == 'c' ? RUN_TILE - FOE_H : 2);
        f.x = f.homeX << 8;
        f.y = f.homeY << 8;
        f.kind = t == 'c' ? RF_CRAWLER : t == 'd' ? RF_HOVER : RF_PATROL;
        f.left = true;
        f.gone = 0;
        if (firstLife) f.paid = false;
      }
      if (t == 'S') {
        r.x = (col * RUN_TILE) << 8;
        r.y = ((row + 1) * RUN_TILE - RUNNER_H) << 8;
      }
      if (firstLife) r.tiles[row][col] = foe || t == 'S' ? '.' : t;
      else if (t == '!') r.tiles[row][col] = t;
    }
  r.foeCount = n;
  r.vx = r.vy = 0;
  r.onRoof = true;
  r.faceLeft = r.shield = r.fell = false;
  r.safe = r.coyote = r.buffered = 0;
  r.item = r.bump = 0;
  memset(r.pops, 0, sizeof r.pops);
  r.clock = 0;
  r.timeLeft = RUN_SECONDS * RUN_HZ;
}

static void newRun(Runner& r) {
  r.score = r.chips = r.chipsTotal = 0;
  r.lives = RUN_LIVES;
  r.played = 0;
  r.bonusTime = r.bonusLives = r.bonusHeight = 0;
  r.newBest = false;
  beginLife(r, true);
  for (int row = 0; row < RUN_ROWS; row++)
    for (int col = 0; col < RUN_COLS; col++) if (r.tiles[row][col] == 'o' || r.tiles[row][col] == '?') r.chipsTotal++;
}

void runnerOpen(Runner& r) {
  newRun(r);
  r.keys = 0;
  setState(r, RS_TITLE);
}

bool runnerBack(Runner& r) {
  if (r.state == RS_HIT) return true;             // over in a second; the next press does something
  if (r.state != RS_PLAY) return false;
  setState(r, RS_PAUSED);
  return true;
}

int runnerCam(const Runner& r) {
  const int cam = px(r.x) - 130, most = RUN_COLS * RUN_TILE - 320;
  return cam < 0 ? 0 : cam > most ? most : cam;
}

// ---- moving a box through the tiles
// Both snap the box to whatever it runs into. moveX: true = hit a wall.
static bool moveX(const Runner& r, int32_t& x, int32_t y, int w, int h, int vx) {
  if (!vx) return false;
  x += vx;
  const int col = tileOf(vx > 0 ? px(x) + w - 1 : px(x));
  for (int row = tileOf(px(y)); row <= tileOf(px(y) + h - 1); row++)
    if (solid(r, col, row)) {
      x = (vx > 0 ? col * RUN_TILE - w : (col + 1) * RUN_TILE) << 8;
      return true;
    }
  return false;
}

enum Contact { AIR, ROOF, CEILING };
// hitCol: the ceiling tile that was hit, the one nearest the middle of the box.
static Contact moveY(const Runner& r, int32_t x, int32_t& y, int w, int h, int vy, int* hitCol = nullptr) {
  const int feetBefore = px(y) + h;
  y += vy;
  const int left = tileOf(px(x)), right = tileOf(px(x) + w - 1);
  if (vy >= 0) {
    const int row = tileOf(px(y) + h), top = row * RUN_TILE;
    for (int col = left; col <= right; col++)
      if (solid(r, col, row) || (tileAt(r, col, row) == '=' && feetBefore <= top)) {
        y = (top - h) << 8;
        return ROOF;
      }
    return AIR;
  }
  const int row = tileOf(px(y)), mid = tileOf(px(x) + w / 2);
  if (!solid(r, left, row) && !solid(r, right, row)) return AIR;
  y = ((row + 1) * RUN_TILE) << 8;
  if (hitCol) *hitCol = solid(r, mid, row) ? mid : solid(r, left, row) ? left : right;
  return CEILING;
}

static bool overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

// ---- things that happen
static void givePoints(Runner& r, int points, int x, int y) {
  r.score += points;
  RunPop* use = &r.pops[0];
  for (RunPop& p : r.pops) if (use->age && (!p.age || p.age > use->age)) use = &p;    // a free one, else the oldest
  *use = {(int16_t)x, (int16_t)y, 1, (uint16_t)points};
}

static void die(Runner& r, bool fell) {
  r.shield = false;
  r.fell = fell;
  r.vy = fell ? 0 : -1200;
  setState(r, RS_HIT);
}

static void hurt(Runner& r) {
  if (r.safe) return;
  if (!r.shield) { die(r, false); return; }
  r.shield = false;
  r.safe = SAFE_STEPS;
}

static void endRun(Runner& r, RunState s) {
  r.newBest = (uint32_t)r.score > r.best;
  if (r.newBest) r.best = r.score;
  if (s == RS_CLEAR && (!r.fastest || r.played < r.fastest)) r.fastest = r.played;
  setState(r, s);
}

static void reachGoal(Runner& r) {
  int up = RUN_ROWS - 3 - tileOf(px(r.y) + RUNNER_H - 1);    // rows above the roof
  up = up < 0 ? 0 : up > 5 ? 5 : up;
  r.bonusHeight = up * HEIGHT_POINTS;
  r.bonusTime = r.timeLeft / RUN_HZ * SECOND_POINTS;
  r.bonusLives = r.lives * LIFE_POINTS;
  r.score += r.bonusHeight + r.bonusTime + r.bonusLives;
  endRun(r, RS_CLEAR);
}

static void hitBlock(Runner& r, int col, int row) {
  char& t = r.tiles[row][col];
  if (t != '?' && t != '!') return;
  r.bumpCol = col;
  r.bumpRow = row;
  r.bump = 8;
  if (t == '?') {
    r.chips++;
    givePoints(r, CHIP_POINTS, col * RUN_TILE, row * RUN_TILE - 12);
  } else {
    r.item = 1;
    r.itemX = (col * RUN_TILE + (RUN_TILE - SHIELD_W) / 2) << 8;
    r.itemY = (row * RUN_TILE) << 8;
    r.itemVx = SLIDE;
    r.itemVy = 0;
  }
  t = 'U';
}

// ---- one step of each part
static void stepPlayer(Runner& r, uint8_t held, uint8_t pressed) {
  const int dir = ((held & RK_RIGHT) != 0) - ((held & RK_LEFT) != 0);
  if (dir) {
    r.faceLeft = dir < 0;
    r.vx += dir * (r.vx * dir < 0 ? TURN : ACCEL);
    if (r.vx > MAX_RUN) r.vx = MAX_RUN;
    if (r.vx < -MAX_RUN) r.vx = -MAX_RUN;
  } else if (r.vx > 0) r.vx = r.vx > FRICTION ? r.vx - FRICTION : 0;
  else r.vx = r.vx < -FRICTION ? r.vx + FRICTION : 0;

  if (r.onRoof) r.coyote = COYOTE;
  else if (r.coyote) r.coyote--;
  if (pressed & RK_JUMP) r.buffered = BUFFER;
  else if (r.buffered) r.buffered--;
  if (r.buffered && r.coyote) {
    r.vy = -JUMP;
    r.buffered = r.coyote = 0;
  }
  r.vy += r.vy >= 0 ? FALL : held & RK_JUMP ? RISE : CUT;
  if (r.vy > MAX_FALL) r.vy = MAX_FALL;

  if (moveX(r, r.x, r.y, RUNNER_W, RUNNER_H, r.vx)) r.vx = 0;
  int col = 0;
  const Contact c = moveY(r, r.x, r.y, RUNNER_W, RUNNER_H, r.vy, &col);
  r.onRoof = c == ROOF;
  if (c != AIR) r.vy = 0;
  if (c == CEILING) hitBlock(r, col, tileOf(px(r.y) - 1));
  if (r.safe) r.safe--;
}

// Chips, wires, the antenna and the drop between buildings.
static void touchTiles(Runner& r) {
  const int x = px(r.x), y = px(r.y);
  if (y > RUN_H) { die(r, true); return; }
  for (int row = tileOf(y); row <= tileOf(y + RUNNER_H - 1); row++)
    for (int col = tileOf(x); col <= tileOf(x + RUNNER_W - 1); col++) {
      const char t = tileAt(r, col, row);
      if (t == 'o') {
        r.tiles[row][col] = '.';
        r.chips++;
        r.score += CHIP_POINTS;
      } else if (t == 'G') {
        reachGoal(r);
        return;
      } else if (t == '^' && overlap(x, y, RUNNER_W, RUNNER_H, col * RUN_TILE + 2, row * RUN_TILE + 8, 12, 8)) {
        hurt(r);
        if (r.state != RS_PLAY) return;
      }
    }
}

// Goes 0 .. size .. 0 over a period.
static int sweep(uint32_t t, int period, int size) {
  const int at = t % period, half = period / 2;
  return (at < half ? at : period - at) * size / half;
}

static void stepFoes(Runner& r, uint8_t held) {
  const int x = px(r.x), y = px(r.y);
  for (int i = 0; i < r.foeCount && r.state == RS_PLAY; i++) {
    RunFoe& f = r.foes[i];
    if (f.gone) { if (f.gone > 1) f.gone--; continue; }
    int fx = px(f.x), fy = px(f.y);
    if (f.kind == RF_CRAWLER) {
      if (fx > x + 260 || fx < x - 260) continue;            // waits where the level put it until it is nearly in view
      f.x += f.left ? -CRAWL : CRAWL;
      const int front = tileOf(f.left ? px(f.x) : px(f.x) + FOE_W - 1), row = tileOf(fy);
      const char below = tileAt(r, front, row + 1);
      if (solid(r, front, row) || !(solid(r, front, row + 1) || below == '=')) {
        f.x -= f.left ? -CRAWL : CRAWL;
        f.left = !f.left;
      }
    } else if (f.kind == RF_HOVER) {
      f.y = (f.homeY + sweep(r.clock + i * 37, 150, 40)) << 8;
      f.left = x < fx;
    } else {
      const int before = f.x;
      f.x = (f.homeX - 40 + sweep(r.clock + i * 37, 200, 80)) << 8;
      if (f.x != before) f.left = f.x < before;
    }
    fx = px(f.x);
    fy = px(f.y);
    if (!overlap(x, y, RUNNER_W, RUNNER_H, fx, fy, FOE_W, FOE_H)) continue;
    if (r.vy > 0 && y + RUNNER_H - fy < 10) {                 // came down on it
      f.gone = WRECK_STEPS;
      r.vy = held & RK_JUMP ? -HIGH_BOUNCE : -BOUNCE;
      r.onRoof = false;
      if (!f.paid) givePoints(r, FOE_POINTS, fx - 2, fy - 12);
      f.paid = true;
    } else hurt(r);
  }
}

static void stepItem(Runner& r) {
  if (!r.item) return;
  if (r.item <= RUN_TILE) {                                   // out of the block, 1 px a step
    r.item++;
    r.itemY -= 256;
  } else {
    r.itemVy = r.itemVy + FALL > MAX_FALL ? MAX_FALL : r.itemVy + FALL;
    if (moveX(r, r.itemX, r.itemY, SHIELD_W, SHIELD_W, r.itemVx)) r.itemVx = -r.itemVx;
    if (moveY(r, r.itemX, r.itemY, SHIELD_W, SHIELD_W, r.itemVy) != AIR) r.itemVy = 0;
    if (px(r.itemY) > RUN_H) { r.item = 0; return; }
  }
  if (!overlap(px(r.x), px(r.y), RUNNER_W, RUNNER_H, px(r.itemX), px(r.itemY), SHIELD_W, SHIELD_W)) return;
  r.item = 0;
  r.shield = true;
}

void runnerStep(Runner& r, uint8_t held, uint8_t pressed) {
  r.keys = held;
  r.tick++;
  switch (r.state) {
    case RS_TITLE:
      if (pressed) { newRun(r); setState(r, RS_PLAY); }
      break;
    case RS_PAUSED:
      if (pressed) setState(r, RS_PLAY);
      break;
    case RS_OVER:
    case RS_CLEAR:
      if (pressed && r.tick > KEYS_AFTER) { newRun(r); setState(r, RS_PLAY); }
      break;
    case RS_HIT:
      if (!r.fell) { r.vy += FALL; r.y += r.vy; }             // tumbles off the screen, through everything
      if (r.tick < HIT_STEPS) break;
      if (--r.lives > 0) { beginLife(r, false); setState(r, RS_PLAY); }
      else endRun(r, RS_OVER);
      break;
    case RS_PLAY:
      r.clock++;
      r.played++;
      if (r.bump) r.bump--;
      for (RunPop& p : r.pops) if (p.age && ++p.age > POP_STEPS) p.age = 0;
      stepPlayer(r, held, pressed);
      touchTiles(r);
      if (r.state == RS_PLAY) stepFoes(r, held);
      if (r.state == RS_PLAY) stepItem(r);
      if (r.state == RS_PLAY && --r.timeLeft <= 0) die(r, false);
      break;
  }
}
