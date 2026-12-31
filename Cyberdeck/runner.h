// RUNNER: a side-scrolling platform game with one level. runner.cpp has the rules and the level, runner_art.cpp
// draws it. No hardware access. Positions are in 1/256 px and time is counted in steps, never in milliseconds, so
// the same key presses always give the same run, on a deck or on a desktop.
#pragma once
#include <stdint.h>

#define RUN_HZ       60      // steps per second
#define RUN_TILE     16      // px
#define RUN_ROWS     11
#define RUN_COLS     220
#define RUN_LIVES    3
#define RUN_SECONDS  150     // per life
#define RUN_MAX_FOES 24
#define RUN_POPS     4

// Screen layout: status line, play area, then the pad (touch) or the key help (T-Deck).
#define RUN_TOP      16
#define RUN_H        (RUN_ROWS * RUN_TILE)
#define RUN_PAD_Y    (RUN_TOP + RUN_H)

enum RunKey : uint8_t { RK_LEFT = 1, RK_RIGHT = 2, RK_JUMP = 4 };    // bits
enum RunState : uint8_t { RS_TITLE, RS_PLAY, RS_PAUSED, RS_HIT, RS_OVER, RS_CLEAR };
enum RunFoeKind : uint8_t { RF_CRAWLER, RF_HOVER, RF_PATROL };       // on a roof, up and down, side to side

#define RUNNER_W 10          // hitboxes, px
#define RUNNER_H 19
#define FOE_W    14
#define FOE_H    12
#define SHIELD_W 12

struct RunFoe {
  int32_t x, y;
  int16_t homeX, homeY;      // px
  uint8_t kind;
  bool left;
  uint8_t gone;              // 0 = alive, else counts down while the wreck is shown, ending at 1
  bool paid;                 // its points have been given; it comes back after a lost life, they don't
};

struct RunPop { int16_t x, y; uint8_t age; uint16_t points; };       // "+100" floating up. age 0 = unused

struct Runner {
  RunState state = RS_TITLE;
  uint32_t tick = 0;         // steps in this state
  uint32_t clock = 0;        // steps played in this life. Drives the foes and the animations, so a pause freezes them
  uint8_t keys = 0;          // RunKey bits held now, to light up the pad

  int score = 0, chips = 0, chipsTotal = 0;
  int lives = RUN_LIVES;
  int timeLeft = 0;          // steps
  uint32_t played = 0;       // steps since the run began, over all lives
  int bonusTime = 0, bonusLives = 0, bonusHeight = 0;                // points given at the antenna
  bool newBest = false;

  uint32_t best = 0;         // best score, and fastest finish in steps (0 = never). The .ino stores these two
  uint32_t fastest = 0;

  int32_t x = 0, y = 0;      // top left of the hitbox
  int vx = 0, vy = 0;        // 1/256 px per step
  bool onRoof = false, faceLeft = false, shield = false, fell = false;
  uint8_t safe = 0;          // steps left of not being hurt again
  uint8_t coyote = 0, buffered = 0;   // steps left to still jump after an edge / to use an early press

  char tiles[RUN_ROWS][RUN_COLS];     // the level as it is now, see LEVEL in runner.cpp
  RunFoe foes[RUN_MAX_FOES];
  int foeCount = 0;
  RunPop pops[RUN_POPS] = {};

  uint8_t item = 0;          // shield from a block: 0 none, 1..16 rising out of it, 17 sliding along
  int32_t itemX = 0, itemY = 0;
  int itemVx = 0, itemVy = 0;
  int16_t bumpCol = 0, bumpRow = 0;   // block just hit from below
  uint8_t bump = 0;
};

void runnerOpen(Runner& r);                               // to the title, keeping the best results
void runnerStep(Runner& r, uint8_t held, uint8_t pressed);   // one step. pressed: keys that went down since the last one
bool runnerBack(Runner& r);                               // back key: true = handled (it paused), false = leave the game
int  runnerCam(const Runner& r);                          // left edge of the play area, px into the level
inline bool runnerMoving(const Runner& r) { return r.state == RS_PLAY || r.state == RS_HIT || r.state == RS_CLEAR; }
