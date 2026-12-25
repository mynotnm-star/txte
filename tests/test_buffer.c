#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "buffer.h"

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #cond); \
            exit(EXIT_FAILURE);                                          \
        }                                                                \
    } while (0)

static int line_is(const Buffer *buf, size_t row, const char *text)
{
    size_t len = strlen(text);
    return row < buf->count && buf->lines[row].len == len
        && (len == 0 || memcmp(buf->lines[row].data, text, len) == 0);
}

static void test_insert_delete(void)
{
    Buffer buf;
    CHECK(buffer_init(&buf));
    CHECK(buf.count == 1 && line_is(&buf, 0, ""));

    CHECK(buffer_insert(&buf, 0, 0, "held", 4));
    CHECK(buffer_insert(&buf, 0, 3, "lo wor", 6));
    CHECK(line_is(&buf, 0, "hello word"));
    CHECK(buffer_delete(&buf, 0, 0, 6));
    CHECK(line_is(&buf, 0, "word"));

    CHECK(!buffer_insert(&buf, 1, 0, "x", 1));
    CHECK(!buffer_insert(&buf, 0, 5, "x", 1));
    CHECK(!buffer_insert(&buf, 0, 0, "a\nb", 3));
    CHECK(!buffer_delete(&buf, 0, 2, 3));
    CHECK(line_is(&buf, 0, "word"));
    buffer_free(&buf);
}

static void test_split_join(void)
{
    Buffer buf;
    CHECK(buffer_init(&buf));
    CHECK(!buffer_join_lines(&buf, 0));
    CHECK(buffer_split_line(&buf, 0, 0));
    CHECK(buffer_join_lines(&buf, 0));
    CHECK(buf.count == 1 && line_is(&buf, 0, ""));

    CHECK(buffer_insert(&buf, 0, 0, "onetwo", 6));
    CHECK(buffer_split_line(&buf, 0, 3));
    CHECK(buffer_split_line(&buf, 0, 0));
    CHECK(buf.count == 3);
    CHECK(line_is(&buf, 0, "") && line_is(&buf, 1, "one") && line_is(&buf, 2, "two"));

    CHECK(!buffer_join_lines(&buf, 2));
    CHECK(buffer_join_lines(&buf, 1));
    CHECK(buffer_join_lines(&buf, 0));
    CHECK(buf.count == 1 && line_is(&buf, 0, "onetwo"));
    buffer_free(&buf);
}

static void test_growth(void)
{
    Buffer buf;
    CHECK(buffer_init(&buf));
    for (size_t i = 0; i < 1000; i++) {
        CHECK(buffer_insert(&buf, i, 0, "abc", 3));
        CHECK(buffer_split_line(&buf, i, 3));
    }
    for (size_t i = 0; i < 1000; i++) {
        CHECK(buffer_insert(&buf, 0, 0, "x", 1));
    }
    CHECK(buf.count == 1001);
    CHECK(buf.lines[0].len == 1003);
    CHECK(line_is(&buf, 999, "abc") && line_is(&buf, 1000, ""));
    buffer_free(&buf);
}

int main(void)
{
    test_insert_delete();
    test_split_join();
    test_growth();
    puts("test_buffer: OK");
    return EXIT_SUCCESS;
}
