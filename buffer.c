#include "buffer.h"

bool buffer_expand(Buffer *b, size_t extra)
{
    if (b->len + extra + 1 <= b->max)
        return true;

    size_t new_max = b->max;
    if (b->max == 0)
        new_max = BUFFER_STARTING_SIZE;
    
    while (new_max < b->max + extra + 1)
        new_max *=2;
    
    char *resized_data = realloc(b->data, new_max);
    if (!resized_data)
        return false;
    
    b->data = resized_data;
    b->max = new_max;

    return true;
}

void buffer_write(Buffer *b, const char *str, size_t n)
{
    if (n == 0 || !buffer_expand(b, n))
        return;
    memcpy(b->data + b->len, str, n);
    b->len += n;
    b->data[b->len] = '\0';
}

void buffer_vprintf(Buffer *b, const  char *fmt, va_list al)
{
    int n = vsnprintf(NULL, 0, fmt, al);

    if (n<0) return;
    if (!buffer_expand(b, (size_t) n)) return;

    vsnprintf(b->data, (size_t) n + 1, fmt, al);
    b->len +=  (size_t)n;
}

void buffer_append(Buffer *dst, Buffer *src)
{
    buffer_write(dst, src->data, src->len);
}

void buffer_free(Buffer *b)
{
    free(b->data);
    b->len = 0;
    b->max = 0;
}