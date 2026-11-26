#ifndef BUFFER_H
#define BUFFER_H

#include <stddef.h>

#define BUFFER_STARTING_SIZE 1024

typedef struct
{
    char *data;
    size_t len;
    size_t max;
} Buffer;

bool buffer_expand(Buffer *b, size_t extra);
void buffer_write(Buffer *b, const char *str, size_t n);
void buffer_vprintf(Buffer *b, const  char *fmt, va_list al);
void buffer_append(Buffer *dst, Buffer *src);
void buffer_free(Buffer *b);

#endif