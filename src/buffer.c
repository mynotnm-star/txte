#include "buffer.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Grow the array until it can hold at least need items. */
static bool grow(void **data, size_t *cap, size_t need, size_t item_size)
{
    if (need <= *cap) {
        return true;
    }
    if (need > SIZE_MAX / item_size) {
        return false;
    }

    size_t new_cap = *cap ? *cap : 16;
    while (new_cap < need) {
        new_cap = new_cap > SIZE_MAX / item_size / 2 ? need : new_cap * 2;
    }

    void *new_data = realloc(*data, new_cap * item_size);
    if (new_data == NULL) {
        return false;
    }
    *data = new_data;
    *cap = new_cap;
    return true;
}

static bool line_reserve(Line *line, size_t need)
{
    void *data = line->data;
    if (!grow(&data, &line->cap, need, 1)) {
        return false;
    }
    line->data = data;
    return true;
}

static bool lines_reserve(Buffer *buf, size_t need)
{
    void *lines = buf->lines;
    if (!grow(&lines, &buf->cap, need, sizeof *buf->lines)) {
        return false;
    }
    buf->lines = lines;
    return true;
}

static bool position_valid(const Buffer *buf, size_t row, size_t col)
{
    return row < buf->count && col <= buf->lines[row].len;
}

bool buffer_init(Buffer *buf)
{
    *buf = (Buffer){0};
    if (!lines_reserve(buf, 1)) {
        return false;
    }
    buf->lines[0] = (Line){0};
    buf->count = 1;
    return true;
}

void buffer_free(Buffer *buf)
{
    for (size_t i = 0; i < buf->count; i++) {
        free(buf->lines[i].data);
    }
    free(buf->lines);
    *buf = (Buffer){0};
}

bool buffer_insert(Buffer *buf, size_t row, size_t col, const char *text, size_t n)
{
    if (!position_valid(buf, row, col)) {
        return false;
    }
    if (n == 0) {
        return true;
    }

    Line *line = &buf->lines[row];
    if (memchr(text, '\n', n) != NULL || n > SIZE_MAX - line->len
        || !line_reserve(line, line->len + n)) {
        return false;
    }

    memmove(line->data + col + n, line->data + col, line->len - col);
    memcpy(line->data + col, text, n);
    line->len += n;
    return true;
}

bool buffer_delete(Buffer *buf, size_t row, size_t col, size_t n)
{
    if (!position_valid(buf, row, col) || n > buf->lines[row].len - col) {
        return false;
    }
    if (n == 0) {
        return true;
    }

    Line *line = &buf->lines[row];
    memmove(line->data + col, line->data + col + n, line->len - col - n);
    line->len -= n;
    return true;
}

bool buffer_split_line(Buffer *buf, size_t row, size_t col)
{
    if (!position_valid(buf, row, col) || !lines_reserve(buf, buf->count + 1)) {
        return false;
    }

    Line *line = &buf->lines[row];
    Line tail = {0};
    size_t tail_len = line->len - col;
    if (tail_len > 0) {
        if (!line_reserve(&tail, tail_len)) {
            return false;
        }
        memcpy(tail.data, line->data + col, tail_len);
        tail.len = tail_len;
        line->len = col;
    }

    memmove(&buf->lines[row + 2], &buf->lines[row + 1],
            (buf->count - row - 1) * sizeof *buf->lines);
    buf->lines[row + 1] = tail;
    buf->count++;
    return true;
}

bool buffer_join_lines(Buffer *buf, size_t row)
{
    if (buf->count < 2 || row >= buf->count - 1) {
        return false;
    }

    Line *next = &buf->lines[row + 1];
    if (!buffer_insert(buf, row, buf->lines[row].len, next->data, next->len)) {
        return false;
    }

    free(next->data);
    memmove(next, next + 1, (buf->count - row - 2) * sizeof *buf->lines);
    buf->count--;
    return true;
}
