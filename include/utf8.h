#ifndef TXTE_UTF8_H
#define TXTE_UTF8_H
#include <stdbool.h>

/* Check whether this byte is a UTF-8 continuation byte. */
static inline bool utf8_continuation(char c)
{
    return ((unsigned char)c & 0xC0) == 0x80;
}
#endif
