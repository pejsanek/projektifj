/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Definuje strukturu parsera, navratove kody a verejne rozhranie syntaktickej analyzy.
 */

#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "lexer.h"

// Navratove kody parsera
typedef enum
{
    PARSER_OK = 0,
    PARSER_LEX_ERROR = 1,
    PARSER_SYNTAX_ERROR = 2,
    PARSER_INTERNAL_ERROR = 99
} ParserResult;

// Udaje, ktore si parser pamata
typedef struct
{
    Lexer *lexer;
    Token current;
    ParserResult error_code;
    bool initialized;
} Parser;

// Nastavi parser a nacita prvy token
void parser_init(Parser *parser, Lexer *lexer);

// Nacita dalsi token
void parser_advance(Parser *parser);

// Overi aktualny token, pri zhode sa posunie dalej
bool parser_expect(Parser *parser, TokenType type);

// Spracuje program a vrati AST; pri chybe vrati NULL
AstNode *parser_parse(Parser *parser);

// Spracuje identifikator, kvalifikovane (ifj26.f) alebo bezne volanie funkcie
// s plnohodnotnymi vyrazmi ako argumentmi; inak vrati uzol identifikatora.
AstNode *parser_parse_identifier_term(Parser *parser);

// Uvolni aktualny token
void parser_free(Parser *parser);

#endif
