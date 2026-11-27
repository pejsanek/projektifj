/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Implementuje precedencnu analyzu pomocou zasobnikov operatorov a operandov a vytvara AST vyrazov.
 */

#include "expression.h"
#include "expression_precedence.h"

/* Limit je docasny; pri prekroceni vratime internu chybu. */
#define EXPR_STACK_LIMIT 512

typedef struct
{
    ExprOp op;
    unsigned int line, column;
} ExprOperator;

static void expr_set_error(Parser *p, ParserResult code)
{
    if (p && p->error_code == PARSER_OK)
        p->error_code = code;
}

static bool expr_get_operator(TokenType token, bool expect_operand, ExprOp *out)
{
    if (expect_operand && (token == TOKEN_MINUS || token == TOKEN_PLUS))
    {
        *out = token == TOKEN_MINUS ? EXPR_OP_NEG : EXPR_OP_POS;
        return true;
    }
    if (expect_operand)
        return false;
    switch (token)
    {
    case TOKEN_PLUS:
        *out = EXPR_OP_ADD;
        return true;
    case TOKEN_MINUS:
        *out = EXPR_OP_SUB;
        return true;
    case TOKEN_MULTIPLY:
        *out = EXPR_OP_MUL;
        return true;
    case TOKEN_DIVIDE:
        *out = EXPR_OP_DIV;
        return true;
    case TOKEN_LESS:
        *out = EXPR_OP_LT;
        return true;
    case TOKEN_LESS_EQUAL:
        *out = EXPR_OP_LE;
        return true;
    case TOKEN_GREATER:
        *out = EXPR_OP_GT;
        return true;
    case TOKEN_GREATER_EQUAL:
        *out = EXPR_OP_GE;
        return true;
    case TOKEN_EQUAL:
        *out = EXPR_OP_EQ;
        return true;
    case TOKEN_NOT_EQUAL:
        *out = EXPR_OP_NE;
        return true;
    default:
        return false;
    }
}

static TokenType expr_token_type(ExprOp op)
{
    switch (op)
    {
    case EXPR_OP_ADD:
        return TOKEN_PLUS;
    case EXPR_OP_SUB:
        return TOKEN_MINUS;
    case EXPR_OP_MUL:
        return TOKEN_MULTIPLY;
    case EXPR_OP_DIV:
        return TOKEN_DIVIDE;
    case EXPR_OP_LT:
        return TOKEN_LESS;
    case EXPR_OP_LE:
        return TOKEN_LESS_EQUAL;
    case EXPR_OP_GT:
        return TOKEN_GREATER;
    case EXPR_OP_GE:
        return TOKEN_GREATER_EQUAL;
    case EXPR_OP_EQ:
        return TOKEN_EQUAL;
    case EXPR_OP_NE:
        return TOKEN_NOT_EQUAL;
    case EXPR_OP_NEG:
        return TOKEN_MINUS;
    case EXPR_OP_POS:
        return TOKEN_PLUS;
    default:
        return TOKEN_ERROR;
    }
}

/* Zoberieme operand/y zo zasobnika a vytvorime AST uzol operatora. */
static bool expr_reduce(Parser *p, ExprOperator operation, AstNode **values, size_t *value_count)
{
    bool unary = operation.op == EXPR_OP_NEG || operation.op == EXPR_OP_POS;
    size_t count = unary ? 1u : 2u;
    if (*value_count < count)
    {
        expr_set_error(p, PARSER_SYNTAX_ERROR);
        return false;
    }
    AstNode *node = ast_new(unary ? AST_UNARY : AST_BINARY, operation.line, operation.column);
    if (!node)
    {
        expr_set_error(p, PARSER_INTERNAL_ERROR);
        return false;
    }
    if (unary)
    {
        node->as.unary.op = expr_token_type(operation.op);
        node->as.unary.operand = values[--*value_count];
    }
    else
    {
        node->as.binary.op = expr_token_type(operation.op);
        node->as.binary.right = values[--*value_count];
        node->as.binary.left = values[--*value_count];
    }
    values[(*value_count)++] = node;
    return true;
}

/* Vratime true, ak token oznacuje koniec vyrazu na urovni volajuceho. */
static bool expr_is_stop(TokenType token)
{
    switch (token)
    {
    case TOKEN_NEWLINE:
    case TOKEN_EOF:
    case TOKEN_DEDENT:
    case TOKEN_COMMA:
    case TOKEN_SEMICOLON:
    case TOKEN_KW_THEN:
    case TOKEN_KW_DO:
    case TOKEN_KW_ELSE:
        return true;
    default:
        return false;
    }
}

/* Jadrove spracovanie: zasobnik operandov + zasobnik operatorov.
 * O redukcii rozhoduje iba vlastna precedencna tabulka timu.
 * Existujuce expression_parse_term() poskytuje listy AST. */
static AstNode *expr_parse_impl(Parser *p, AstNode *prefix)
{
    if (!p || !p->initialized || p->error_code != PARSER_OK)
    {
        ast_free(prefix);
        return NULL;
    }
    AstNode *values[EXPR_STACK_LIMIT] = {0};
    ExprOperator ops[EXPR_STACK_LIMIT];
    size_t value_count = 0, op_count = 0;
    bool expect_operand = true;
    unsigned int parenthesis_depth = 0;
    bool saw_any = prefix != NULL;
    if (prefix)
    {
        values[value_count++] = prefix;
        expect_operand = false;
    }

    for (;;)
    {
        TokenType type = p->current.type;
        if (type == TOKEN_ERROR)
        {
            expr_set_error(p, PARSER_LEX_ERROR);
            goto fail;
        }
        if (type == TOKEN_RPAREN && parenthesis_depth == 0)
            break;
        if (expr_is_stop(type))
        {
            if (parenthesis_depth != 0)
            {
                expr_set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
            break;
        }
        if (type == TOKEN_LPAREN)
        {
            if (!expect_operand || op_count == EXPR_STACK_LIMIT)
            {
                expr_set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
            unsigned int start_line = p->current.line;
            unsigned int start_column = p->current.column;
            parser_advance(p);
            if (p->error_code != PARSER_OK)
                goto fail;
            /* Prazdne zatvorky su literal Unit, nie grupovany vyraz. */
            if (p->current.type == TOKEN_RPAREN)
            {
                if (value_count == EXPR_STACK_LIMIT)
                {
                    expr_set_error(p, PARSER_INTERNAL_ERROR);
                    goto fail;
                }
                AstNode *unit = ast_new(AST_LITERAL, start_line, start_column);
                if (!unit)
                {
                    expr_set_error(p, PARSER_INTERNAL_ERROR);
                    goto fail;
                }
                unit->as.literal.token_type = TOKEN_LPAREN;
                unit->as.literal.text = ast_copy_string("()");
                if (!unit->as.literal.text)
                {
                    ast_free(unit);
                    expr_set_error(p, PARSER_INTERNAL_ERROR);
                    goto fail;
                }
                values[value_count++] = unit;
                expect_operand = false;
                saw_any = true;
                parser_advance(p);
                if (p->error_code != PARSER_OK)
                    goto fail;
                continue;
            }
            ops[op_count++] = (ExprOperator){EXPR_OP_LPAREN, start_line, start_column};
            parenthesis_depth++;
            continue;
        }
        if (type == TOKEN_RPAREN)
        {
            if (expect_operand)
            {
                expr_set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
            while (op_count && ops[op_count - 1].op != EXPR_OP_LPAREN)
            {
                if (!expr_reduce(p, ops[--op_count], values, &value_count))
                    goto fail;
            }
            if (!op_count)
            {
                expr_set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
            op_count--;
            parenthesis_depth--;
            parser_advance(p);
            if (p->error_code != PARSER_OK)
                goto fail;
            continue;
        }
        ExprOp incoming;
        if (expr_get_operator(type, expect_operand, &incoming))
        {
            /* Rozhodnutie shift/reduce podla tabulky timu. */
            while (op_count && ops[op_count - 1].op != EXPR_OP_LPAREN)
            {
                char relation = expression_precedence_relation(ops[op_count - 1].op, incoming);
                if (relation == '<')
                    break;
                if (relation != '>')
                {
                    expr_set_error(p, PARSER_SYNTAX_ERROR);
                    goto fail;
                }
                if (!expr_reduce(p, ops[--op_count], values, &value_count))
                    goto fail;
            }
            if (op_count == EXPR_STACK_LIMIT)
            {
                expr_set_error(p, PARSER_INTERNAL_ERROR);
                goto fail;
            }
            ops[op_count++] = (ExprOperator){incoming, p->current.line, p->current.column};
            parser_advance(p);
            if (p->error_code != PARSER_OK)
                goto fail;
            expect_operand = true;
            saw_any = true;
            continue;
        }
        if (!expect_operand || value_count == EXPR_STACK_LIMIT)
        {
            expr_set_error(p, PARSER_SYNTAX_ERROR);
            goto fail;
        }
        /* Literal, identifikator alebo Unit (). */
        AstNode *term = expression_parse_term(p);
        if (!term)
            goto fail;
        values[value_count++] = term;
        expect_operand = false;
        saw_any = true;
    }

    if (!saw_any || expect_operand)
    {
        expr_set_error(p, PARSER_SYNTAX_ERROR);
        goto fail;
    }
    while (op_count)
    {
        ExprOperator op = ops[--op_count];
        if (op.op == EXPR_OP_LPAREN)
        {
            expr_set_error(p, PARSER_SYNTAX_ERROR);
            goto fail;
        }
        if (!expr_reduce(p, op, values, &value_count))
            goto fail;
    }
    if (value_count != 1)
    {
        expr_set_error(p, PARSER_SYNTAX_ERROR);
        goto fail;
    }
    return values[0];

fail:
    for (size_t i = 0; i < value_count; i++)
        ast_free(values[i]);
    return NULL;
}

AstNode *expression_parse_with_table(Parser *p)
{
    return expr_parse_impl(p, NULL);
}

AstNode *expression_parse_from_prefix(Parser *p, AstNode *prefix)
{
    return expr_parse_impl(p, prefix);
}