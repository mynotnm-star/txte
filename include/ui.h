#ifndef TXTE_UI_H
#define TXTE_UI_H
#include <stdint.h>
#include "editor.h"
#include "tree.h"

typedef enum {
    EV_NONE, EV_ERROR, EV_TEXT, EV_CTRL, EV_ENTER, EV_ESC, EV_BACKSPACE, EV_DELETE,
    EV_LEFT, EV_RIGHT, EV_UP, EV_DOWN, EV_HOME, EV_END, EV_PAGE_UP, EV_PAGE_DOWN,
    EV_CLICK, EV_WHEEL_UP, EV_WHEEL_DOWN
} EventType;

typedef struct {
    EventType type;
    char text[5]; /* EV_TEXT carries one UTF-8 character. */
    char ctrl;    /* EV_CTRL carries a lowercase control-key letter. */
    int x, y;
} Event;

typedef enum { HIT_NONE, HIT_FILE, HIT_CODE, HIT_SAVE, HIT_OPEN, HIT_FILES, HIT_QUIT } HitType;
typedef struct { HitType type; size_t row, col; } Hit;

bool ui_init(void);
void ui_shutdown(void);
void ui_draw(Editor *ed, Tree *tree, bool files_focus, const char *message);
Event ui_read(void);
/* Item under the mouse on the most recently drawn screen. */
Hit ui_hit(const Editor *ed, const Tree *tree, int x, int y);
int ui_page_size(void);
#endif
