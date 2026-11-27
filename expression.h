/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Definuje verejne rozhranie modulu vyrazovej analyzy.
 */

#ifndef EXPRESSION_H
#define EXPRESSION_H

#include "parser.h"

/* Spracuje jeden termin: identifikator, literal alebo hodnotu Unit ().
 * Tato funkcia nespracuvava operatory ani zlozene vyrazy. */
AstNode *expression_parse_term(Parser *parser);

/* Verejny vstup pre parser vyrazov.
 * Spracuje cely vyraz s pomocou precedencnej analyzy. */
AstNode *expression_parse(Parser *parser);

/* Spracuje vyraz pomocou precedencnych vztahov.
 * Implementacia je v expression_precedence_core.c.
 * Pouziva precedencne vztahy definovane v
 * expression_precedence_table.c. */
AstNode *expression_parse_with_table(Parser *parser);

/* Pokracuje vo vyraze po tom, ako parser precital prvy identifikator.
 * Pri volani prebera vlastnictvo uzla prefix. */
AstNode *expression_parse_from_prefix(Parser *parser, AstNode *prefix);

#endif /* EXPRESSION_H */