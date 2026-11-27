/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Zabezpecuje vytvaranie a uvolnovanie uzlov abstraktneho syntaktickeho stromu a kopirovanie retazcov.
 */

#include "ast.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Vytvorenie noveho AST uzla
AstNode *ast_new(AstKind kind, unsigned int line, unsigned int column)
{
    AstNode *node = calloc(1, sizeof(*node));
    if (node == NULL)
    {
        return NULL;
    }

    node->kind = kind;
    node->location.line = line;
    node->location.column = column;
    node->inferred_type = AST_TYPE_UNKNOWN;
    return node;
}

// Kopirovanie retazca do vlastnej pamate
char *ast_copy_string(const char *source)
{
    if (source == NULL)
    {
        return NULL;
    }

    size_t length = strlen(source);
    if (length == SIZE_MAX)
    {
        return NULL;
    }

    char *copy = malloc(length + 1);
    if (copy == NULL)
    {
        return NULL;
    }

    memcpy(copy, source, length + 1);
    return copy;
}

// Uvolnenie uzla, jeho deti a dalsich uzlov
void ast_free(AstNode *node)
{
    if (node == NULL)
    {
        return;
    }

    switch (node->kind)
    {
    case AST_PROGRAM:
        ast_free(node->as.program.functions);
        break;
    case AST_FUNCTION:
        free(node->as.function.name);
        ast_free(node->as.function.params);
        ast_free(node->as.function.body);
        break;
    case AST_PARAMETER:
        free(node->as.parameter.name);
        break;
    case AST_BLOCK:
        ast_free(node->as.block.statements);
        break;
    case AST_VAR_DECL:
        free(node->as.var_decl.name);
        ast_free(node->as.var_decl.initializer);
        break;
    case AST_ASSIGN:
        free(node->as.assign.name);
        ast_free(node->as.assign.value);
        break;
    case AST_IF:
        ast_free(node->as.if_stmt.condition);
        ast_free(node->as.if_stmt.then_block);
        ast_free(node->as.if_stmt.else_block);
        break;
    case AST_WHILE:
        ast_free(node->as.while_stmt.condition);
        ast_free(node->as.while_stmt.body);
        break;
    case AST_RETURN:
        ast_free(node->as.return_stmt.value);
        break;
    case AST_EXPR_STMT:
        ast_free(node->as.expr_stmt.expression);
        break;
    case AST_CALL:
        free(node->as.call.name);
        ast_free(node->as.call.args);
        break;
    case AST_IDENTIFIER:
        free(node->as.identifier.name);
        break;
    case AST_LITERAL:
        free(node->as.literal.text);
        break;
    case AST_UNARY:
        ast_free(node->as.unary.operand);
        break;
    case AST_BINARY:
        ast_free(node->as.binary.left);
        ast_free(node->as.binary.right);
        break;
    }

    ast_free(node->next);
    free(node);
}
