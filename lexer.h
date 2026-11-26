#ifndef LEXER_H
#define LEXER_H

#include <stdio.h>
#include <stdbool.h>
#include "token.h"

//Curent read info
typedef struct {
    FILE *source;
    int current_char;
    unsigned int line;
    unsigned int column;
    bool has_error;
} Lexer;

//Initialization
void lexer_init(Lexer *lexer, FILE *source);

Token lexer_next_token(Lexer *lexer);

void token_free(Token *token);

#endif