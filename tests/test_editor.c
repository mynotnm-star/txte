#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "editor.h"

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #cond); \
            exit(EXIT_FAILURE);                                          \
        }                                                                \
    } while (0)

int main(void)
{
    char dir[] = "/tmp/txte-test.XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[64];
    snprintf(path, sizeof path, "%s/a.txt", dir);

    Editor ed = {0};
    CHECK(editor_open(&ed, path)); /* Opening a path that doesn't exist should create a new buffer. */
    CHECK(editor_insert(&ed, "я", strlen("я")));
    CHECK(editor_newline(&ed));
    CHECK(editor_insert(&ed, "b", 1));

    editor_move(&ed, MOVE_UP);
    CHECK(ed.row == 0 && ed.col == 0); /* The cursor should stop at a character boundary. */
    editor_move(&ed, MOVE_RIGHT);
    CHECK(ed.col == 2);
    CHECK(editor_backspace(&ed));
    CHECK(ed.buf.lines[0].len == 0);
    CHECK(editor_delete(&ed)); /* Deleting the newline joins the two lines. */
    CHECK(ed.buf.count == 1 && ed.buf.lines[0].len == 1);

    CHECK(editor_newline(&ed));
    CHECK(editor_save(&ed) && !ed.dirty);
    CHECK(editor_open(&ed, path));
    CHECK(ed.buf.count == 2 && ed.buf.lines[0].len == 0 && ed.buf.lines[1].len == 1);

    CHECK(!editor_open(&ed, dir)); /* A failed open must leave the current file untouched. */
    CHECK(strcmp(ed.path, path) == 0 && ed.buf.count == 2);

    buffer_free(&ed.buf);
    CHECK(unlink(path) == 0 && rmdir(dir) == 0);
    puts("test_editor: OK");
    return EXIT_SUCCESS;
}
