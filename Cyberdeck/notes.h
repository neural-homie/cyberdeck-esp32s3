// Note text: word wrap, cursor movement and editing on UiState. No hardware access.
#pragma once
#include "ui.h"

// The wrapped line that begins at text[start]: sets end (exclusive, without the newline) and returns
// where the next line begins, or -1 if this is the last one.
int noteWrap(const char* text, int start, int& end);
void noteLocate(const char* text, int pos, int& line, int& col);   // text position -> line and column
int notePosAt(const char* text, int line, int col);                // and back, clamped to the text
int noteLines(const char* text);

bool noteInsert(UiState& s, char c);        // printable ASCII or '\n', at the cursor. false = refused or full
bool noteBackspace(UiState& s);
void noteMove(UiState& s, int delta);       // cursor by characters
void noteMoveLine(UiState& s, int delta);   // cursor by lines, keeping the column
void noteScroll(UiState& s, int delta);     // view by lines, cursor stays
void noteShowCursor(UiState& s);            // scroll just enough to see the cursor

bool noteBlank(const char* text);
void noteTitle(const char* text, char* out, int size);   // first line with something on it
