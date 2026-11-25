#include "gen.h"
#include <stdbool.h>
#include <varargs.h>
#include <memory.h>
#include <stdlib.h>

typedef struct
{
    char *data;
    size_t len;
    size_t max;
} Buffer;

static bool buffer_expand(Buffer *b, size_t extra)
{
    if (b->len + extra + 1 <= b->max)
        return true;

    size_t new_max = b->max;
    if (b->max == 0)
        new_max = 1024;
    
    while (new_max < b->max + extra + 1)
        new_max *=2
    
    char *resized_data = realloc(b->data, new_max);
    if (!resized_data)
        return false;
    
    b->data = resized_data;
    b->max = new_max

    return true;
}

static void buffer_write(Buffer *b, const char *str, size_t n)
{
    if (n == 0 || !buffer_expand(b, n))
        return;
    memcpy(b->data + b->len, str, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void emit(Buffer *b, const char *fmt, ...)
{
    
}

int generate(AstNode *program, FILE *outs)
{
    if (!program || !outs) return 1;
    if (program.kind != AST_PROGRAM) return 2;
    

}