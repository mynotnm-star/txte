#ifndef TXTE_TREE_H
#define TXTE_TREE_H
#include <stdbool.h>
#include <stddef.h>
#include "editor.h"

typedef struct { char name[256]; bool dir; } Entry;
typedef struct {
    char dir[PATH_SIZE];
    Entry *items; /* Keep '..' first, followed by directories and then files. */
    size_t count, selected, top;
} Tree;

/* Leave tree unchanged if the operation fails. */
bool tree_load(Tree *tree, const char *dir);
void tree_free(Tree *tree);
typedef enum { TREE_FAIL, TREE_DIR, TREE_FILE } TreeResult;

/* Enter a directory, or put the selected file path in out. */
TreeResult tree_activate(Tree *tree, char *out, size_t size);
#endif
