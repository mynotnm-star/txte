#ifndef TXTE_BUFFER_H
#define TXTE_BUFFER_H

#include <stdbool.h>
#include <stddef.h>

/*
 * A line of text without a trailing '\n'. data may be NULL when cap is 0.
 * The data is not guaranteed to end with a null byte; use len instead.
 */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Line;

/* buffer_init always leaves the buffer with at least one line. */
typedef struct {
    Line *lines;
    size_t count;
    size_t cap;
} Buffer;

/*
 * Column positions and lengths are measured in bytes.
 * Functions return false for an invalid position or allocation failure.
 * In either case, the buffer is left unchanged.
 */
bool buffer_init(Buffer *buf);
void buffer_free(Buffer *buf);

/* text must not contain '\n' or point into this buffer. */
bool buffer_insert(Buffer *buf, size_t row, size_t col, const char *text, size_t n);
bool buffer_delete(Buffer *buf, size_t row, size_t col, size_t n);

/* Move everything from col to the end of row onto row + 1. */
bool buffer_split_line(Buffer *buf, size_t row, size_t col);
/* Append row + 1 to row. */
bool buffer_join_lines(Buffer *buf, size_t row);

#endif
