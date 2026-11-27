/* Projekt IFJ 2026
 *  Marián Heimlich (xheimlm00)
 *
 *  Definuje druhy tokenov a strukturu tokenu.
 */

#ifndef TOKEN_H
#define TOKEN_H

#include <stddef.h>

typedef enum
{

    // Special tokens
    TOKEN_EOF,
    TOKEN_ERROR,
    TOKEN_NEWLINE,
    TOKEN_INDENT,
    TOKEN_DEDENT,

    // Identifiers and literals
    TOKEN_IDENTIFIER,
    TOKEN_INT_LITERAL,
    TOKEN_DOUBLE_LITERAL,
    TOKEN_STRING_LITERAL,
    TOKEN_MULTILINE_STRING_LITERAL,

    // Keywords
    TOKEN_KW_DEF,
    TOKEN_KW_DO,
    TOKEN_KW_DOUBLE,
    TOKEN_KW_ELSE,
    TOKEN_KW_IF,
    TOKEN_KW_IMPORT,
    TOKEN_KW_INT,
    TOKEN_KW_RETURN,
    TOKEN_KW_STRING,
    TOKEN_KW_THEN,
    TOKEN_KW_UNIT,
    TOKEN_KW_VAL,
    TOKEN_KW_VAR,
    TOKEN_KW_WHILE,
    TOKEN_KW_BOOLEAN,
    TOKEN_KW_CASE,
    TOKEN_KW_CLASS,
    TOKEN_KW_EXTENSION,
    TOKEN_KW_FOR,
    TOKEN_KW_LIST,
    TOKEN_KW_MATCH,
    TOKEN_KW_TYPE,

    // Operators
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_MULTIPLY,
    TOKEN_DIVIDE,

    // Comparison ops.
    TOKEN_ASSIGN,
    TOKEN_EQUAL,
    TOKEN_NOT_EQUAL,
    TOKEN_LESS,
    TOKEN_LESS_EQUAL,
    TOKEN_GREATER,
    TOKEN_GREATER_EQUAL,

    // Special ops.
    TOKEN_ARROW,
    TOKEN_PIPE,

    // Brackets
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_COMMA,
    TOKEN_SEMICOLON,
    TOKEN_COLON,
    TOKEN_DOT,
    TOKEN_AT

} TokenType;

typedef struct
{
    TokenType type;
    char *lexeme;
    size_t length;
    unsigned int line;
    unsigned int column;
} Token;

#endif