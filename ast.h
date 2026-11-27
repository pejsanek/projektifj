/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Definuje strukturu AST, druhy uzlov, datove typy a rozhranie na pracu so stromom.
 */

#ifndef AST_H
#define AST_H

#include "token.h"
#include <stdbool.h>
#include <stddef.h>

// AST strom pre zakladny jazyk IFJ26.

typedef struct AstNode AstNode;

typedef enum
{
    AST_PROGRAM,
    AST_FUNCTION,
    AST_PARAMETER,
    AST_BLOCK,
    AST_VAR_DECL,
    AST_ASSIGN,
    AST_IF,
    AST_WHILE,
    AST_RETURN,
    AST_EXPR_STMT,
    AST_CALL,
    AST_IDENTIFIER,
    AST_LITERAL,
    AST_UNARY,
    AST_BINARY
} AstKind;

typedef enum
{
    AST_TYPE_UNKNOWN, /* typ este nepozname */
    AST_TYPE_INT,
    AST_TYPE_DOUBLE,
    AST_TYPE_STRING,
    AST_TYPE_UNIT,
    AST_TYPE_BOOLEAN /* vysledok porovnavania */
} AstType;

typedef struct
{
    unsigned int line;
    unsigned int column;
} AstLocation;

struct AstNode
{
    AstKind kind;
    AstLocation location;
    AstType inferred_type; /* typ doplni semantika */
    AstNode *next;         /* dalsi uzol v zozname */

    union {
        struct
        {
            AstNode *functions; /* zoznam funkcii */
        } program;

        struct
        {
            char *name;
            bool is_main;
            AstNode *params;     /* zoznam parametrov */
            AstType return_type; /* neznamy, ak nebol uvedeny */
            bool has_return_type;
            AstNode *body; /* blok alebo jeden vyraz ci volanie */
        } function;

        struct
        {
            char *name;
            AstType type; /* typ parametra */
            unsigned int id;
        } parameter;

        struct
        {
            AstNode *statements; /* zoznam prikazov */
        } block;

        struct
        {
            char *name;
            bool is_mutable; /* true = var, false = val */
            bool has_type;
            AstType declared_type;
            AstNode *initializer; /* vyraz alebo volanie funkcie */
            unsigned int id;
        } var_decl;

        struct
        {
            char *name;
            AstNode *value; /* vyraz alebo volanie funkcie */
            AstNode *decl;
        } assign;

        struct
        {
            AstNode *condition;
            AstNode *then_block; /* blok prikazov */
            AstNode *else_block; /* blok else je povinny */
        } if_stmt;

        struct
        {
            AstNode *condition;
            AstNode *body; /* blok prikazov */
        } while_stmt;

        struct
        {
            AstNode *value; /* NULL pri return bez hodnoty */
        } return_stmt;

        struct
        {
            AstNode *expression; /* vyraz alebo volanie funkcie */
        } expr_stmt;

        struct
        {
            char *name;
            AstNode *args; /* argumenty, zatial len termy */
        } call;

        struct
        {
            char *name;
            AstNode *decl;
        } identifier;

        struct
        {
            TokenType token_type; /* typ literalu */
            char *text;           /* text literalu ulozeny v AST */
        } literal;

        struct
        {
            TokenType op; /* napr. minus */
            AstNode *operand;
        } unary;

        struct
        {
            TokenType op; /* napr. plus alebo mensie ako */
            AstNode *left;
            AstNode *right;
        } binary;
    } as;
};

AstNode *ast_new(AstKind kind, unsigned int line, unsigned int column);
char *ast_copy_string(const char *source);
void ast_free(AstNode *node);

#endif
