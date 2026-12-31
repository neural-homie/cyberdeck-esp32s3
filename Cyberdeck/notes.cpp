#include "notes.h"
#include <string.h>

int noteWrap(const char* t, int start, int& end) {
  int n = 0, space = -1;
  while (n < NOTE_COLS && t[start + n] && t[start + n] != '\n') {
    if (t[start + n] == ' ') space = n;
    n++;
  }
  end = start + n;
  if (!t[end]) return -1;
  if (t[end] == '\n') return end + 1;
  if (t[end] == ' ') return ++end;             // the space that didn't fit hangs off the edge, unseen
  if (space >= 0) end = start + space + 1;     // break after the last space, else mid-word
  return end;
}

void noteLocate(const char* t, int pos, int& line, int& col) {
  int start = 0, end, next;
  for (line = 0; (next = noteWrap(t, start, end)) >= 0 && pos >= next; line++) start = next;
  col = pos - start;
}

int notePosAt(const char* t, int line, int col) {
  if (line < 0) return 0;
  int start = 0, end, next;
  while ((next = noteWrap(t, start, end)) >= 0 && line-- > 0) start = next;
  if (next < 0 && line > 0) return end;        // below the text
  int last = next == end ? end - 1 : end;      // after a soft wrap, "end" is already the next line's start
  return start + col < last ? start + col : last;
}

int noteLines(const char* t) {
  int n = 1, start = 0, end;
  while ((start = noteWrap(t, start, end)) >= 0) n++;
  return n;
}

bool noteInsert(UiState& s, char c) {
  int len = (int)strlen(s.note);
  if ((c != '\n' && (c < 32 || c > 126)) || len >= NOTE_MAX) return false;
  memmove(s.note + s.noteCur + 1, s.note + s.noteCur, len - s.noteCur + 1);
  s.note[s.noteCur++] = c;
  noteShowCursor(s);
  return true;
}

bool noteBackspace(UiState& s) {
  if (s.noteCur == 0) return false;
  memmove(s.note + s.noteCur - 1, s.note + s.noteCur, strlen(s.note + s.noteCur) + 1);
  s.noteCur--;
  noteShowCursor(s);
  return true;
}

void noteMove(UiState& s, int delta) {
  int len = (int)strlen(s.note), pos = s.noteCur + delta;
  s.noteCur = pos < 0 ? 0 : pos > len ? len : pos;
  noteShowCursor(s);
}

void noteMoveLine(UiState& s, int delta) {
  int line, col;
  noteLocate(s.note, s.noteCur, line, col);
  line += delta;
  if (line >= 0 && line < noteLines(s.note)) s.noteCur = notePosAt(s.note, line, col);
  noteShowCursor(s);
}

void noteScroll(UiState& s, int delta) {
  int most = noteLines(s.note) - uiNoteRows(s);
  s.noteLine += delta;
  if (s.noteLine > most) s.noteLine = most;
  if (s.noteLine < 0) s.noteLine = 0;
}

void noteShowCursor(UiState& s) {
  int line, col, rows = uiNoteRows(s);
  noteLocate(s.note, s.noteCur, line, col);
  if (line < s.noteLine) s.noteLine = line;
  if (line >= s.noteLine + rows) s.noteLine = line - rows + 1;
  noteScroll(s, 0);                            // deleting lines can leave the view past the end
}

bool noteBlank(const char* t) { return t[strspn(t, " \n")] == 0; }

void noteTitle(const char* t, char* out, int size) {
  t += strspn(t, " \n");
  int n = 0;
  while (n < size - 1 && t[n] && t[n] != '\n') { out[n] = t[n]; n++; }
  out[n] = 0;
}
