#include "tree.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int compare(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    bool xp = strcmp(x->name, "..") == 0, yp = strcmp(y->name, "..") == 0;
    if (xp != yp) return xp ? -1 : 1;
    if (x->dir != y->dir) return x->dir ? -1 : 1;
    return strcmp(x->name, y->name);
}

bool tree_load(Tree *tree, const char *dir)
{
    Tree next = {0};
    if ((size_t)snprintf(next.dir, sizeof next.dir, "%s", dir) >= sizeof next.dir) return false;
    DIR *handle = opendir(dir);
    if (handle == NULL) return false;

    size_t cap = 0;
    struct dirent *d;
    bool ok = true;
    while ((d = readdir(handle)) != NULL) {
        if (d->d_name[0] == '.' && strcmp(d->d_name, "..") != 0) continue;
        if (next.count == cap) {
            cap = cap ? cap * 2 : 32;
            Entry *items = realloc(next.items, cap * sizeof *items);
            if (items == NULL) { ok = false; break; }
            next.items = items;
        }
        Entry *e = &next.items[next.count++];
        snprintf(e->name, sizeof e->name, "%s", d->d_name);
        char path[PATH_SIZE + 256];
        snprintf(path, sizeof path, "%s/%s", dir, d->d_name);
        struct stat st;
        e->dir = stat(path, &st) == 0 && S_ISDIR(st.st_mode);
    }
    closedir(handle);
    if (!ok) { free(next.items); return false; }
    if (next.count > 0) qsort(next.items, next.count, sizeof *next.items, compare);
    tree_free(tree);
    *tree = next;
    return true;
}

void tree_free(Tree *tree)
{
    free(tree->items);
    *tree = (Tree){0};
}

TreeResult tree_activate(Tree *tree, char *out, size_t size)
{
    if (tree->selected >= tree->count) return TREE_FAIL;
    const Entry *e = &tree->items[tree->selected];
    char path[PATH_SIZE + 256];
    if (strcmp(e->name, "..") == 0) {
        snprintf(path, sizeof path, "%s", tree->dir);
        char *slash = strrchr(path, '/');
        if (slash == NULL) return TREE_FAIL;
        slash[slash == path ? 1 : 0] = '\0';
    } else {
        snprintf(path, sizeof path, "%s/%s", strcmp(tree->dir, "/") ? tree->dir : "", e->name);
    }
    if (e->dir) {
        return tree_load(tree, path) ? TREE_DIR : TREE_FAIL;
    }
    return (size_t)snprintf(out, size, "%s", path) < size ? TREE_FILE : TREE_FAIL;
}
