// Doodle canvas: pen, eraser, undo, thumbnails and the file format, on UiState. No hardware access.
#pragma once
#include <stddef.h>
#include "ui.h"

// The part of the screen that changed, so a stroke can be shown without pushing a whole frame. x1, y1 exclusive.
struct DoodleArea {
  int x0 = SCREEN_W, y0 = SCREEN_H, x1 = 0, y1 = 0;
  bool empty() const { return x0 >= x1 || y0 >= y1; }
  void add(int ax0, int ay0, int ax1, int ay1);     // clipped to the screen
};

// Puts the pen down at (x, y) if it was up (saving an undo step), else draws from where it was. Uses the current
// tool. Points outside the canvas are fine; only what falls inside is drawn. area grows by what changed, glow included.
void doodlePenTo(UiState& s, int x, int y, DoodleArea& area);
// Moves the trackball cursor by (dx, dy), drawing if the pen is down.
void doodleCursor(UiState& s, int dx, int dy, DoodleArea& area);
// One of the tool strip's keys: 1-4 colour, s size, e eraser, u undo, c clear. true = the picture changed.
bool doodleKey(UiState& s, char key);
bool doodleBlank(const UiState& s);

void doodleThumb(const uint8_t* px, uint8_t* out);  // DOODLE_W x DOODLE_H -> THUMB_W x THUMB_H

// File format: a version byte, then runs of one colour. Low 3 bits = colour, high 5 = length - 1;
// 31 there means the next byte holds length - 32. An empty canvas is 447 bytes, and the worst case DOODLE_FILE_MAX.
#define DOODLE_FILE_MAX (DOODLE_BYTES + 1)
size_t doodleEncode(const uint8_t* px, uint8_t* out);
bool doodleDecode(const uint8_t* in, size_t n, uint8_t* px);   // false = damaged; what couldn't be read is left empty
