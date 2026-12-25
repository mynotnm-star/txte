#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "ui.h"
#include "utf8.h"

typedef struct {
    Editor ed;
    Tree tree;
    bool files_focus, running;
    /* armed means quit was requested; confirm means the last action was also quit. */
    bool quit_armed, quit_confirm;
    const char *message;
} App;

/* Text currently being entered in the status bar. */
static bool prompt(App *app, const char *label, char *out, size_t size)
{
    size_t len = 0;
    out[0] = '\0';
    for (;;) {
        char message[PATH_SIZE + 32];
        snprintf(message, sizeof message, "%s (Esc - cancel): %s", label, out);
        ui_draw(&app->ed, &app->tree, false, message);
        Event ev = ui_read();
        if (ev.type == EV_ERROR || ev.type == EV_ESC) return false;
        if (ev.type == EV_ENTER) return len > 0;
        if (ev.type == EV_BACKSPACE) {
            while (len > 0 && utf8_continuation(out[--len])) {}
        } else if (ev.type == EV_TEXT && len + strlen(ev.text) < size) {
            memcpy(out + len, ev.text, strlen(ev.text));
            len += strlen(ev.text);
        }
        out[len] = '\0';
    }
}

static void open_file(App *app, const char *path)
{
    if (app->ed.dirty) app->message = "Save first (Ctrl+S)";
    else if (!editor_open(&app->ed, path)) app->message = "Open failed";
    else app->files_focus = false;
}

/* Ask for a new file name. Don't overwrite an existing file without confirmation. */
static bool choose_name(App *app)
{
    char name[PATH_SIZE];
    if (!prompt(app, "Save as", name, sizeof name)) return false;
    if (access(name, F_OK) == 0) {
        ui_draw(&app->ed, &app->tree, false, "File exists. Overwrite? (y/n)");
        Event ev;
        do { ev = ui_read(); } while (ev.type == EV_NONE);
        if (ev.type != EV_TEXT || strcmp(ev.text, "y") != 0) {
            app->message = "Not saved";
            return false;
        }
    }
    strcpy(app->ed.path, name);
    return true;
}

static void save(App *app)
{
    bool unnamed = app->ed.path[0] == '\0';
    if (unnamed && !choose_name(app)) return;
    if (editor_save(&app->ed)) {
        app->message = "Saved";
    } else {
        app->message = "Save failed";
        if (unnamed) app->ed.path[0] = '\0';
    }
    if (!tree_load(&app->tree, app->tree.dir)) app->message = "Saved, but cannot read directory";
}

static void open_prompt(App *app)
{
    char name[PATH_SIZE];
    if (prompt(app, "Open", name, sizeof name)) open_file(app, name);
}

static void quit(App *app)
{
    if (!app->ed.dirty || app->quit_confirm) {
        app->running = false;
        return;
    }
    app->message = "Unsaved changes! Quit again to discard, Ctrl+S to save";
    app->quit_armed = true;
}

static void activate(App *app)
{
    char path[PATH_SIZE];
    switch (tree_activate(&app->tree, path, sizeof path)) {
    case TREE_FILE: open_file(app, path); break;
    case TREE_FAIL: app->message = "Cannot open directory"; break;
    case TREE_DIR: break;
    }
}

static void click(App *app, int x, int y)
{
    Hit hit = ui_hit(&app->ed, &app->tree, x, y);
    switch (hit.type) {
    case HIT_FILE: app->files_focus = true; app->tree.selected = hit.row; activate(app); break;
    case HIT_CODE: app->files_focus = false; app->ed.row = hit.row; app->ed.col = hit.col; break;
    case HIT_SAVE: save(app); break;
    case HIT_OPEN: open_prompt(app); break;
    case HIT_FILES: app->files_focus = !app->files_focus; break;
    case HIT_QUIT: quit(app); break;
    case HIT_NONE: break;
    }
}

static void files_key(App *app, EventType type)
{
    Tree *t = &app->tree;
    if ((type == EV_UP || type == EV_WHEEL_UP) && t->selected > 0) t->selected--;
    else if ((type == EV_DOWN || type == EV_WHEEL_DOWN) && t->selected + 1 < t->count) t->selected++;
    else if (type == EV_ENTER) activate(app);
    else if (type == EV_ESC) app->files_focus = false;
}

static void editor_key(App *app, const Event *ev)
{
    Editor *ed = &app->ed;
    bool ok = true;
    switch (ev->type) {
    case EV_LEFT: editor_move(ed, MOVE_LEFT); break;
    case EV_RIGHT: editor_move(ed, MOVE_RIGHT); break;
    case EV_UP: case EV_WHEEL_UP: editor_move(ed, MOVE_UP); break;
    case EV_DOWN: case EV_WHEEL_DOWN: editor_move(ed, MOVE_DOWN); break;
    case EV_HOME: editor_move(ed, MOVE_HOME); break;
    case EV_END: editor_move(ed, MOVE_END); break;
    case EV_PAGE_UP: case EV_PAGE_DOWN:
        for (int i = ui_page_size(); i > 0; i--)
            editor_move(ed, ev->type == EV_PAGE_UP ? MOVE_UP : MOVE_DOWN);
        break;
    case EV_TEXT: ok = editor_insert(ed, ev->text, strlen(ev->text)); break;
    case EV_ENTER: ok = editor_newline(ed); break;
    case EV_BACKSPACE: ok = editor_backspace(ed); break;
    case EV_DELETE: ok = editor_delete(ed); break;
    default: break;
    }
    if (!ok) app->message = "Edit failed (out of memory?)";
}

int app_run(const char *path)
{
    App app = {.running = true, .message = ""};
    char cwd[PATH_SIZE];
    int status = EXIT_FAILURE;
    if (!buffer_init(&app.ed.buf) || (path != NULL && !editor_open(&app.ed, path))
        || getcwd(cwd, sizeof cwd) == NULL || !tree_load(&app.tree, cwd)) {
        fprintf(stderr, "txte: не удалось открыть файл или каталог\n");
    } else if (!ui_init()) {
        fprintf(stderr, "txte: не удалось инициализировать терминал\n");
    } else {
        status = EXIT_SUCCESS;
        while (app.running) {
            ui_draw(&app.ed, &app.tree, app.files_focus, app.message);
            Event ev = ui_read();
            if (ev.type == EV_NONE) continue;
            if (ev.type == EV_ERROR) { status = EXIT_FAILURE; break; }
            app.message = "";
            /* Any action other than quitting again cancels the confirmation. */
            app.quit_confirm = app.quit_armed;
            app.quit_armed = false;
            bool quitting = ev.type == EV_CTRL && ev.ctrl == 'q';
            if (quitting) { quit(&app); continue; }
            if (ev.type == EV_CLICK) {
                click(&app, ev.x, ev.y);
            } else if (ev.type == EV_CTRL) {
                if (ev.ctrl == 's') save(&app);
                else if (ev.ctrl == 'o') open_prompt(&app);
                else if (ev.ctrl == 'e') app.files_focus = !app.files_focus;
            } else if (app.files_focus) {
                files_key(&app, ev.type);
            } else {
                editor_key(&app, &ev);
            }
        }
        ui_shutdown();
    }
    tree_free(&app.tree);
    buffer_free(&app.ed.buf);
    return status;
}
