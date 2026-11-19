#include "ast.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Vytvorenie noveho AST uzla
AstNode *ast_new(AstKind kind, unsigned int line, unsigned int column)
{
    AstNode *node = calloc(1, sizeof(*node));
    if (node == NULL)
    {
        return NULL;
    }

    node->kind = kind;
    node->location.line = line;
    node->location.column = column;
    node->inferred_type = AST_TYPE_UNKNOWN;
    return node;
}

// Kopirovanie retazca do vlastnej pamate
char *ast_copy_string(const char *source)
{
    if (source == NULL)
    {
        return NULL;
    }

    size_t length = strlen(source);
    if (length == SIZE_MAX)
    {
        return NULL;
    }

    char *copy = malloc(length + 1);
    if (copy == NULL)
    {
        return NULL;
    }

    memcpy(copy, source, length + 1);
    return copy;
}