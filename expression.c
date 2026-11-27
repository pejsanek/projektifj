/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Spracovava zakladne operandy vyrazov, literaly, identifikatory a volania funkcii.
 */

#include "expression.h"

/* Nastavime chybu iba vtedy, ak parser nema skor zaznamenanu chybu. */
static void expression_error(Parser *parser, ParserResult error)
{
    if (parser != NULL && parser->error_code == PARSER_OK)
    {
        parser->error_code = error;
    }
}

/* Pri preskakovani tokenov musime zachovat ich text pre AST.
 * Text skopirujeme este pred volanim parser_advance(). */
static AstNode *copy_token_to_ast(Parser *parser, AstKind kind)
{
    AstNode *node = ast_new(kind, parser->current.line, parser->current.column);
    if (node == NULL)
    {
        expression_error(parser, PARSER_INTERNAL_ERROR);
        return NULL;
    }

    const char *text = parser->current.lexeme;
    if (text == NULL)
    {
        expression_error(parser, PARSER_INTERNAL_ERROR);
        ast_free(node);
        return NULL;
    }

    char *copy = ast_copy_string(text);
    if (copy == NULL)
    {
        expression_error(parser, PARSER_INTERNAL_ERROR);
        ast_free(node);
        return NULL;
    }

    if (kind == AST_IDENTIFIER)
    {
        node->as.identifier.name = copy;
    }
    else
    {
        node->as.literal.token_type = parser->current.type;
        node->as.literal.text = copy;
    }

    parser_advance(parser);
    if (parser->error_code != PARSER_OK)
    {
        ast_free(node);
        return NULL;
    }
    return node;
}

/* Zisti, ci token moze byt jednoduchy literal. */
static bool is_literal(TokenType type)
{
    return type == TOKEN_INT_LITERAL || type == TOKEN_DOUBLE_LITERAL || type == TOKEN_STRING_LITERAL ||
           type == TOKEN_MULTILINE_STRING_LITERAL;
}

/* Rozpozname identifikator, literal alebo hodnotu Unit ().
 * Neparsujeme zatvorkovy vyraz ako (a + b); ten patri do precedencnej analyzy. */
AstNode *expression_parse_term(Parser *parser)
{
    if (parser == NULL)
        return NULL;
    if (!parser->initialized || parser->error_code != PARSER_OK)
        return NULL;

    if (parser->current.type == TOKEN_IDENTIFIER)
    {
        return parser_parse_identifier_term(parser);
    }
    if (is_literal(parser->current.type))
    {
        return copy_token_to_ast(parser, AST_LITERAL);
    }
    if (parser->current.type == TOKEN_LPAREN)
    {
        unsigned int line = parser->current.line;
        unsigned int column = parser->current.column;

        parser_advance(parser);
        if (parser->error_code != PARSER_OK)
            return NULL;

        /* V tejto verzii je zo zatvoriek povolene iba prazdne (). */
        if (parser->current.type != TOKEN_RPAREN)
        {
            expression_error(parser, PARSER_SYNTAX_ERROR);
            return NULL;
        }

        AstNode *node = ast_new(AST_LITERAL, line, column);
        if (node == NULL)
        {
            expression_error(parser, PARSER_INTERNAL_ERROR);
            return NULL;
        }
        node->as.literal.token_type = TOKEN_LPAREN;
        node->as.literal.text = ast_copy_string("()");
        if (node->as.literal.text == NULL)
        {
            expression_error(parser, PARSER_INTERNAL_ERROR);
            ast_free(node);
            return NULL;
        }

        parser_advance(parser);
        if (parser->error_code != PARSER_OK)
        {
            ast_free(node);
            return NULL;
        }
        return node;
    }

    expression_error(parser, PARSER_SYNTAX_ERROR);
    return NULL;
}

/* Verejna funkcia pre kompletne vyrazy. */
AstNode *expression_parse(Parser *parser)
{
    return expression_parse_with_table(parser);
}