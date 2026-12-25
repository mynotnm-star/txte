#include "ui.h"
#include <ctype.h>
#include <locale.h>
#include <notcurses/notcurses.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include "app.h"
#include "utf8.h"

#define C_BG 0x0a0e1a
#define C_PANEL 0x0e1424
#define C_LINE 0x131d33
#define C_TEXT 0xd6e2f5
#define C_ACCENT 0x2ea8ff
#define C_DIM 0x4f6f99
#define C_BORDER 0x1f4e79
#define C_KEYWORD 0xb48cff
#define C_STRING 0xf2d675
#define C_NUMBER 0x4fd6c9
#define LEFT_W 28
#define RIGHT_W 30

static struct notcurses *nc;
static struct ncplane *plane;
static struct termios saved;
static unsigned rows, cols;

typedef struct { int left, right, width, height; } Layout;

static Layout layout(void)
{
    Layout l = {cols >= 80 ? LEFT_W : 0, cols >= 110 ? RIGHT_W : 0, 0, (int)rows - 3};
    l.width = (int)cols - l.left - l.right;
    return l;
}

bool ui_init(void)
{
    setlocale(LC_ALL, "");
    if (tcgetattr(STDIN_FILENO, &saved) != 0) return false;
    notcurses_options options = {.flags = NCOPTION_SUPPRESS_BANNERS};
    nc = notcurses_core_init(&options, NULL);
    if (nc == NULL) return false;
    /* Let these shortcuts reach the app instead of ncurses. */
    struct termios raw;
    if (notcurses_linesigs_disable(nc) != 0 || tcgetattr(STDIN_FILENO, &raw) != 0) {
        ui_shutdown();
        return false;
    }
    raw.c_iflag &= ~(tcflag_t)IXON;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0
        || notcurses_mice_enable(nc, NCMICE_BUTTON_EVENT) != 0) {
        ui_shutdown();
        return false;
    }
    plane = notcurses_stdplane(nc);
    notcurses_stddim_yx(nc, &rows, &cols);
    return true;
}

void ui_shutdown(void)
{
    notcurses_stop(nc);
    nc = NULL;
    tcsetattr(STDIN_FILENO, TCSANOW, &saved);
}

Event ui_read(void)
{
    ncinput in;
    uint32_t id = notcurses_get_blocking(nc, &in);
    Event ev = {.type = EV_NONE};
    if (id == (uint32_t)-1 || id == NCKEY_EOF) { ev.type = EV_ERROR; return ev; }
    if (in.evtype == NCTYPE_RELEASE) return ev;
    ev.x = in.x;
    ev.y = in.y;
    switch (id) {
    case NCKEY_RESIZE: notcurses_refresh(nc, &rows, &cols); break;
    case NCKEY_UP: ev.type = EV_UP; break;
    case NCKEY_DOWN: ev.type = EV_DOWN; break;
    case NCKEY_LEFT: ev.type = EV_LEFT; break;
    case NCKEY_RIGHT: ev.type = EV_RIGHT; break;
    case NCKEY_HOME: ev.type = EV_HOME; break;
    case NCKEY_END: ev.type = EV_END; break;
    case NCKEY_PGUP: ev.type = EV_PAGE_UP; break;
    case NCKEY_PGDOWN: ev.type = EV_PAGE_DOWN; break;
    case NCKEY_DEL: ev.type = EV_DELETE; break;
    case NCKEY_BACKSPACE: case 8: case 127: ev.type = EV_BACKSPACE; break;
    case NCKEY_ENTER: case '\r': case '\n': ev.type = EV_ENTER; break;
    case NCKEY_ESC: ev.type = EV_ESC; break;
    case NCKEY_BUTTON1: ev.type = EV_CLICK; break;
    case NCKEY_SCROLL_UP: ev.type = EV_WHEEL_UP; break;
    case NCKEY_SCROLL_DOWN: ev.type = EV_WHEEL_DOWN; break;
    default:
        if (ncinput_ctrl_p(&in) && id < 128) {
            ev.type = EV_CTRL;
            ev.ctrl = (char)tolower((int)id);
            if (ev.ctrl == 'i') { ev.type = EV_TEXT; strcpy(ev.text, "\t"); }
        } else if (id == '\t' || (id >= 32 && !nckey_synthesized_p(id))) {
            ev.type = EV_TEXT;
            if (id == '\t') strcpy(ev.text, "\t");
            else memcpy(ev.text, in.utf8, sizeof ev.text);
        }
    }
    return ev;
}

int ui_page_size(void)
{
    return rows > 6 ? (int)rows - 5 : 1;
}

static void color(uint32_t fg, uint32_t bg)
{
    ncplane_set_fg_rgb(plane, fg);
    ncplane_set_bg_rgb(plane, bg);
}

static void text(int y, int x, int width, const char *s)
{
    if (width > 0) ncplane_putnstr_yx(plane, y, x, (size_t)width, s);
}

/* Buffer lines aren't null-terminated, so copy the character explicitly. */
static void glyph(int y, int x, const char *s, size_t n)
{
    char g[16] = {0};
    memcpy(g, s, n < sizeof g ? n : sizeof g - 1);
    ncplane_putstr_yx(plane, y, x, g);
}

static void fill(int y, int x, int width)
{
    for (int i = 0; i < width; i++) ncplane_putchar_yx(plane, y, x + i, ' ');
}

static void panel(int x, int width, int height, const char *title, bool active)
{
    color(active ? C_ACCENT : C_BORDER, C_PANEL);
    for (int y = 1; y <= height; y++) {
        fill(y, x, width);
        text(y, x, 4, "│");
        text(y, x + width - 1, 4, "│");
    }
    for (int i = 1; i < width - 1; i++) {
        text(1, x + i, 4, "─");
        text(height, x + i, 4, "─");
    }
    text(1, x, 4, "╭");
    text(1, x + width - 1, 4, "╮");
    text(height, x, 4, "╰");
    text(height, x + width - 1, 4, "╯");
    color(C_ACCENT, C_PANEL);
    text(1, x + 2, width - 4, title);
}

static void files_panel(Tree *tree, const Editor *ed, bool focus, Layout l)
{
    panel(0, l.left, l.height, " Project ", focus);
    size_t visible = (size_t)(l.height - 2);
    if (tree->selected < tree->top) tree->top = tree->selected;
    if (tree->selected >= tree->top + visible) tree->top = tree->selected - visible + 1;
    const char *open = strrchr(ed->path, '/');
    open = open ? open + 1 : ed->path;
    for (size_t i = 0; i < visible && tree->top + i < tree->count; i++) {
        const Entry *e = &tree->items[tree->top + i];
        bool selected = focus && tree->top + i == tree->selected;
        int y = 2 + (int)i;
        color(selected ? C_BG : e->dir ? C_ACCENT : strcmp(e->name, open) ? C_TEXT : C_STRING,
              selected ? C_ACCENT : C_PANEL);
        fill(y, 1, l.left - 2);
        text(y, 2, 2, e->dir ? "▸" : "·");
        text(y, 4, l.left - 6, e->name);
    }
}

static const struct { const char *label; HitType hit; } actions[] = {
    {" Ctrl+S  Save ", HIT_SAVE}, {" Ctrl+O  Open ", HIT_OPEN},
    {" Ctrl+E  Files ", HIT_FILES}, {" Ctrl+Q  Quit ", HIT_QUIT},
};
#define ACTIONS (int)(sizeof actions / sizeof actions[0])
#define ACTIONS_Y 7

static void about_panel(Layout l)
{
    int x = (int)cols - l.right;
    panel(x, l.right, l.height, " About ", false);
    color(C_ACCENT, C_PANEL);
    text(2, x + 3, 24, "t x t e  //");
    color(C_TEXT, C_PANEL);
    text(3, x + 3, 24, "TextENGINE v" TXTE_VERSION);
    color(C_DIM, C_PANEL);
    text(4, x + 3, 24, "by MATRIX: code group");
    for (int i = 0; i < ACTIONS && ACTIONS_Y + i < l.height; i++) {
        color(C_TEXT, C_LINE);
        fill(ACTIONS_Y + i, x + 2, l.right - 4);
        text(ACTIONS_Y + i, x + 2, l.right - 4, actions[i].label);
    }
}

static bool keyword(const char *s, size_t n)
{
    static const char *const words[] = {
        "int", "char", "void", "return", "if", "else", "for", "while", "do",
        "switch", "case", "break", "continue", "struct", "typedef", "enum",
        "static", "const", "bool", "size_t", "sizeof", "default", "unsigned",
    };
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strlen(words[i]) == n && memcmp(words[i], s, n) == 0) return true;
    }
    return false;
}

static bool word_byte(unsigned char c)
{
    return isalnum(c) || c == '_';
}

/* Convert the byte offset to a screen column; tabs count as four spaces. Wide characters aren't handled here. */
static size_t advance(size_t x, char c)
{
    if (c == '\t') return x + 4 - x % 4;
    return utf8_continuation(c) ? x : x + 1;
}

static size_t column(const Line *line, size_t col)
{
    size_t x = 0;
    for (size_t i = 0; i < col; i++) x = advance(x, line->data[i]);
    return x;
}

/* Highlight one line at a time; multi-line comments aren't tracked. */
static void code_line(int y, int x, int width, const Line *line, size_t left, uint32_t bg)
{
    const char *s = line->data;
    size_t first = 0;
    while (first < line->len && isspace((unsigned char)s[first])) first++;
    bool directive = first < line->len && s[first] == '#';

    size_t at = 0;
    for (size_t i = 0, end; i < line->len; i = end) {
        unsigned char c = (unsigned char)s[i];
        uint32_t fg = C_TEXT;
        end = i + 1;
        if (c == '/' && end < line->len && s[end] == '/') {
            fg = C_DIM;
            end = line->len;
        } else if (c == '"' || c == '\'') {
            fg = C_STRING;
            while (end < line->len && s[end] != (char)c)
                end += s[end] == '\\' && end + 1 < line->len ? 2 : 1;
            if (end < line->len) end++;
        } else if (word_byte(c)) {
            while (end < line->len && word_byte((unsigned char)s[end])) end++;
            if (isdigit(c)) fg = C_NUMBER;
            else if (keyword(s + i, end - i)) fg = C_KEYWORD;
        } else {
            while (end < line->len && utf8_continuation(s[end])) end++;
        }
        if (directive && fg == C_TEXT) fg = C_KEYWORD;

        color(fg, bg);
        for (size_t j = i; j < end;) {
            size_t n = 1;
            while (j + n < end && utf8_continuation(s[j + n])) n++;
            int w = s[j] == '\t' ? 4 - (int)(at % 4) : 1;
            if (at >= left && at - left + (size_t)w <= (size_t)width) {
                int sx = x + (int)(at - left);
                if (s[j] == '\t') fill(y, sx, w);
                else if ((unsigned char)s[j] < 32 || s[j] == 127) text(y, sx, 1, "?");
                else glyph(y, sx, s + j, n);
            }
            at += (size_t)w;
            j += n;
        }
    }
}

void ui_draw(Editor *ed, Tree *tree, bool files_focus, const char *message)
{
    notcurses_stddim_yx(nc, &rows, &cols);
    ncplane_set_bg_rgb(plane, C_BG);
    ncplane_erase(plane);
    for (int y = 0; y < (int)rows; y++) { color(C_TEXT, C_BG); fill(y, 0, (int)cols); }
    if (rows < 10 || cols < 30) {
        text(0, 0, (int)cols, "Window too small");
        notcurses_render(nc);
        return;
    }
    color(C_ACCENT, C_BG);
    text(0, 1, (int)cols - 2, "txte │ TextENGINE v" TXTE_VERSION " │ MATRIX: code group");

    Layout l = layout();
    const char *name = ed->path[0] ? ed->path : "untitled";
    const char *base = strrchr(name, '/');
    base = base ? base + 1 : name;
    if (l.left) files_panel(tree, ed, files_focus, l);
    if (l.right) about_panel(l);
    panel(l.left, l.width, l.height, "", !files_focus);
    color(C_BG, C_ACCENT);
    text(1, l.left + 2, l.width - 4, base);

    int visible = l.height - 2, code_x = l.left + 8, code_w = l.width - 9;
    size_t cursor = column(&ed->buf.lines[ed->row], ed->col);
    if (ed->row < ed->top) ed->top = ed->row;
    if (ed->row >= ed->top + (size_t)visible) ed->top = ed->row - (size_t)visible + 1;
    if (cursor < ed->left) ed->left = cursor;
    if (cursor >= ed->left + (size_t)code_w) ed->left = cursor - (size_t)code_w + 1;

    for (int i = 0; i < visible && ed->top + (size_t)i < ed->buf.count; i++) {
        size_t row = ed->top + (size_t)i;
        uint32_t bg = row == ed->row ? C_LINE : C_PANEL;
        color(row == ed->row ? C_ACCENT : C_DIM, bg);
        fill(i + 2, l.left + 1, l.width - 2);
        char number[24];
        snprintf(number, sizeof number, "%4zu", row + 1);
        text(i + 2, l.left + 2, 5, number);
        code_line(i + 2, code_x, code_w, &ed->buf.lines[row], ed->left, bg);
    }

    char status[PATH_SIZE + 96];
    snprintf(status, sizeof status, " %s │ Ln %zu, Col %zu │ UTF-8 %s", name,
             ed->row + 1, cursor + 1, ed->dirty ? "│ ● Modified" : "");
    color(C_BG, C_ACCENT);
    fill((int)rows - 2, 0, (int)cols);
    text((int)rows - 2, 0, (int)cols, status);
    color(C_STRING, C_BG);
    text((int)rows - 1, 1, (int)cols - 2, message);
    /* Draw the block cursor as a cell on top of the character. */
    if (!files_focus) {
        const Line *line = &ed->buf.lines[ed->row];
        int y = (int)(ed->row - ed->top) + 2, sx = code_x + (int)(cursor - ed->left);
        color(C_BG, C_ACCENT);
        size_t n = 1;
        while (ed->col + n < line->len && utf8_continuation(line->data[ed->col + n])) n++;
        if (ed->col < line->len && (unsigned char)line->data[ed->col] > 32)
            glyph(y, sx, line->data + ed->col, n);
        else
            fill(y, sx, 1);
    }
    notcurses_render(nc);
}

Hit ui_hit(const Editor *ed, const Tree *tree, int x, int y)
{
    Hit hit = {HIT_NONE, 0, 0};
    Layout l = layout();
    if (y < 2 || y >= l.height) return hit;
    if (x < l.left) {
        size_t i = tree->top + (size_t)(y - 2);
        if (i < tree->count) hit = (Hit){HIT_FILE, i, 0};
    } else if (x >= (int)cols - l.right) {
        int i = y - ACTIONS_Y;
        if (i >= 0 && i < ACTIONS) hit.type = actions[i].hit;
    } else {
        size_t row = ed->top + (size_t)(y - 2);
        if (row >= ed->buf.count) row = ed->buf.count - 1;
        const Line *line = &ed->buf.lines[row];
        size_t target = ed->left + (size_t)(x > l.left + 8 ? x - l.left - 8 : 0), col = 0;
        for (size_t at = 0; col < line->len && at < target; col++)
            at = advance(at, line->data[col]);
        while (col < line->len && utf8_continuation(line->data[col])) col++;
        hit = (Hit){HIT_CODE, row, col};
    }
    return hit;
}
