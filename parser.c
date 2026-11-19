#include "parser.h"

#include <stddef.h>

// Zapamata prvu chybu, aby sa nestratila pri dalsom spracovani
static void parser_set_error(Parser *parser, ParserResult error)
{
    if (parser != NULL && parser->error_code == PARSER_OK)
    {
        parser->error_code = error;
    }
}

// Nacita prvy token z lexeru
void parser_init(Parser *parser, Lexer *lexer)
{
    if (parser == NULL)
    {
        return;
    }

    parser->lexer = lexer;
    parser->current = (Token){0};
    parser->error_code = PARSER_OK;
    parser->initialized = false;

    if (lexer == NULL)
    {
        parser_set_error(parser, PARSER_INTERNAL_ERROR);
        return;
    }

    parser->current = lexer_next_token(lexer);
    parser->initialized = true;
    if (parser->current.type == TOKEN_ERROR || lexer->has_error)
    {
        parser_set_error(parser, PARSER_LEX_ERROR);
    }
}

// Posunie sa na dalsi token a uvolni stary
void parser_advance(Parser *parser)
{
    if (parser == NULL || !parser->initialized || parser->error_code != PARSER_OK)
    {
        return;
    }

    token_free(&parser->current);
    parser->current = lexer_next_token(parser->lexer);

    if (parser->current.type == TOKEN_ERROR || parser->lexer->has_error)
    {
        parser_set_error(parser, PARSER_LEX_ERROR);
    }
}

// Skontroluje, ci prisiel ocakavany token
bool parser_expect(Parser *parser, TokenType type)
{
    if (parser == NULL || !parser->initialized || parser->error_code != PARSER_OK)
    {
        return false;
    }

    if (parser->current.type != type)
    {
        parser_set_error(parser, PARSER_SYNTAX_ERROR);
        return false;
    }

    parser_advance(parser);
    return parser->error_code == PARSER_OK;
}

// Sem sa neskor doplni spracovanie programu podla vlastnej LL gramatiky
AstNode *parser_parse(Parser *parser)
{
    if (parser == NULL)
    {
        return NULL;
    }
    if (!parser->initialized)
    {
        parser_set_error(parser, PARSER_INTERNAL_ERROR);
        return NULL;
    }
    if (parser->error_code != PARSER_OK)
    {
        return NULL;
    }

    // Zatial nevrati uspesny vysledok, lebo parser nie je dokonceny.
    parser_set_error(parser, PARSER_SYNTAX_ERROR);
    return NULL;
}

// Uvolni token, ktory parser drzi
void parser_free(Parser *parser)
{
    if (parser == NULL)
    {
        return;
    }

    if (parser->initialized)
    {
        token_free(&parser->current);
    }
    parser->initialized = false;
    parser->lexer = NULL;
}
