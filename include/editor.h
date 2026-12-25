#ifndef TXTE_EDITOR_H
#define TXTE_EDITOR_H
#include "buffer.h"

#define PATH_SIZE 1024

typedef struct {
    Buffer buf;
    char path[PATH_SIZE];
    size_t row, col, top, left; /* col is a byte offset; left is a screen column. */
    bool dirty;
} Editor;

typedef enum { MOVE_LEFT, MOVE_RIGHT, MOVE_UP, MOVE_DOWN, MOVE_HOME, MOVE_END } Move;

/* A missing file is opened as a new buffer. On failure, ed stays unchanged. */
bool editor_open(Editor *ed, const char *path);
bool editor_save(Editor *ed);
void editor_move(Editor *ed, Move move);
bool editor_insert(Editor *ed, const char *text, size_t n);
bool editor_newline(Editor *ed);
bool editor_backspace(Editor *ed);
bool editor_delete(Editor *ed);
#endif
