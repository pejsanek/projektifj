/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Definuje kategorie operatorov a rozhranie na urcovanie precedencnych vztahov.
 */

#ifndef EXPRESSION_PRECEDENCE_H
#define EXPRESSION_PRECEDENCE_H

// Precedencne vztahy implementuje expression_precedence_table.c

typedef enum
{
    EXPR_OP_ADD,
    EXPR_OP_SUB,
    EXPR_OP_MUL,
    EXPR_OP_DIV,
    EXPR_OP_LT,
    EXPR_OP_LE,
    EXPR_OP_GT,
    EXPR_OP_GE,
    EXPR_OP_EQ,
    EXPR_OP_NE,
    EXPR_OP_NEG,
    EXPR_OP_POS,
    EXPR_OP_LPAREN,
    EXPR_OP_END
} ExprOp;

/* Vrati '<' = presun novy operator, '>' = redukuj vrchol,
 * '!' = neplatna kombinacia. Vztahy doplni tim podla vlastnej tabulky. */
char expression_precedence_relation(ExprOp on_stack, ExprOp incoming);

#endif