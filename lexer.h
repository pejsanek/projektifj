/* Projekt IFJ 2026
 *  Marián Heimlich (xheimlm00)
 *
 *  Definuje strukturu lexera a jeho verejne rozhranie.
 */

#ifndef LEXER_H
#define LEXER_H

#include "token.h"
#include <stdbool.h>
#include <stdio.h>

// Curent read info
typedef struct
{
    FILE *source;
    int current_char;
    unsigned int line;
    unsigned int column;
    bool has_error;

    unsigned int indent_stack[256];
    int indent_top;
    int pending_dedents;

    bool at_line_start;
    bool line_has_token;
    int paren_depth;

    bool newline_before_token; /* pred poslednym tokenom bol v zatvorkach LF */
} Lexer;

// Initialization
void lexer_init(Lexer *lexer, FILE *source);

Token lexer_next_token(Lexer *lexer);

void token_free(Token *token);

#endif