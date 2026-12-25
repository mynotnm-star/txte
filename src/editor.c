#include "editor.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "utf8.h"

bool editor_open(Editor *ed, const char *path)
{
    Buffer buf;
    if (strlen(path) >= PATH_SIZE || !buffer_init(&buf)) {
        return false;
    }
    FILE *f = fopen(path, "rb");
    bool ok = f != NULL || errno == ENOENT;
    int c;
    while (ok && f != NULL && (c = getc(f)) != EOF) {
        size_t last = buf.count - 1, len = buf.lines[last].len;
        char byte = (char)c;
        ok = c == '\n' ? buffer_split_line(&buf, last, len)
                       : buffer_insert(&buf, last, len, &byte, 1);
    }
    if (f != NULL) {
        ok = ok && !ferror(f);
        fclose(f);
    }
    if (!ok) {
        buffer_free(&buf);
        return false;
    }
    buffer_free(&ed->buf);
    *ed = (Editor){.buf = buf};
    strcpy(ed->path, path);
    return true;
}

/* Write to a temporary file, then rename it so a failed save won't damage the original. */
bool editor_save(Editor *ed)
{
    char *real = realpath(ed->path, NULL); /* Resolve the target so we don't replace the symlink itself. */
    const char *target = real != NULL ? real : ed->path;
    char tmp[PATH_SIZE + 4096];
    int len = snprintf(tmp, sizeof tmp, "%s.XXXXXX", target);
    int fd = len > 0 && (size_t)len < sizeof tmp ? mkstemp(tmp) : -1;
    FILE *f = fd >= 0 ? fdopen(fd, "wb") : NULL;
    if (f == NULL) {
        if (fd >= 0) {
            close(fd);
            unlink(tmp);
        }
        free(real);
        return false;
    }

    struct stat st;
    mode_t mask = umask(0);
    umask(mask);
    mode_t mode = stat(target, &st) == 0 ? st.st_mode & 07777 : 0666 & ~mask;
    bool ok = fchmod(fd, mode) == 0;
    for (size_t i = 0; ok && i < ed->buf.count; i++) {
        const Line *line = &ed->buf.lines[i];
        ok = (line->len == 0 || fwrite(line->data, 1, line->len, f) == line->len)
             && (i + 1 == ed->buf.count || fputc('\n', f) != EOF);
    }
    ok = ok && fflush(f) == 0 && fsync(fd) == 0;
    ok = fclose(f) == 0 && ok;
    ok = ok && rename(tmp, target) == 0;
    if (!ok) {
        unlink(tmp);
    } else {
        ed->dirty = false;
    }
    free(real);
    return ok;
}

static bool continuation(const Line *line, size_t i)
{
    return i < line->len && utf8_continuation(line->data[i]);
}

static size_t prev_char(const Line *line, size_t i)
{
    do { i--; } while (i > 0 && continuation(line, i));
    return i;
}

static size_t next_char(const Line *line, size_t i)
{
    do { i++; } while (continuation(line, i));
    return i;
}

void editor_move(Editor *ed, Move move)
{
    const Line *line = &ed->buf.lines[ed->row];
    switch (move) {
    case MOVE_LEFT:
        if (ed->col > 0) ed->col = prev_char(line, ed->col);
        else if (ed->row > 0) ed->col = ed->buf.lines[--ed->row].len;
        break;
    case MOVE_RIGHT:
        if (ed->col < line->len) ed->col = next_char(line, ed->col);
        else if (ed->row + 1 < ed->buf.count) { ed->row++; ed->col = 0; }
        break;
    case MOVE_UP: if (ed->row > 0) ed->row--; break;
    case MOVE_DOWN: if (ed->row + 1 < ed->buf.count) ed->row++; break;
    case MOVE_HOME: ed->col = 0; break;
    case MOVE_END: ed->col = line->len; break;
    }
    line = &ed->buf.lines[ed->row];
    if (ed->col > line->len) ed->col = line->len;
    while (ed->col > 0 && continuation(line, ed->col)) ed->col--;
}

bool editor_insert(Editor *ed, const char *text, size_t n)
{
    if (!buffer_insert(&ed->buf, ed->row, ed->col, text, n)) return false;
    ed->col += n;
    ed->dirty = true;
    return true;
}

bool editor_newline(Editor *ed)
{
    if (!buffer_split_line(&ed->buf, ed->row, ed->col)) return false;
    ed->row++;
    ed->col = 0;
    ed->dirty = true;
    return true;
}

bool editor_delete(Editor *ed)
{
    const Line *line = &ed->buf.lines[ed->row];
    bool ok;
    if (ed->col < line->len) {
        ok = buffer_delete(&ed->buf, ed->row, ed->col, next_char(line, ed->col) - ed->col);
    } else if (ed->row + 1 < ed->buf.count) {
        ok = buffer_join_lines(&ed->buf, ed->row);
    } else {
        return true;
    }
    ed->dirty = ed->dirty || ok;
    return ok;
}

bool editor_backspace(Editor *ed)
{
    if (ed->row == 0 && ed->col == 0) return true;
    editor_move(ed, MOVE_LEFT);
    return editor_delete(ed);
}
