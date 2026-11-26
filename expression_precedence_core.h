#ifndef EXPRESSION_PRECEDENCE_CORE_H
#define EXPRESSION_PRECEDENCE_CORE_H
#include "expression.h"

/* Vytvori AST vyrazu s pouzitim precedencnej tabulky zadanej timom. */
AstNode *expression_parse_with_table(Parser *parser);
AstNode *expression_parse_from_prefix(Parser *parser, AstNode *prefix);
#endif