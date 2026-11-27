/* Projekt IFJ 2026
 *  Martin Žirko (xzirkom00)
 *
 *  Urcuje precedencne vztahy medzi operatormi na zaklade ich priority a asociativity.
 */

/*
 * Vysledok: '<' = vloz prichadzajuci operator na zasobnik,
 *           '>' = najprv spracuj operator zo zasobnika,
 *           '!' = nepovolena kombinacia.
 *
 * Tento modul rozhoduje len medzi operatormi. Zatvorky,
 * operandy a koniec vyrazu riesi expression_precedence_core.c.
 */

#include "expression_precedence.h"

/* Poradie: vacsie cislo znamena vyssiu prioritu. */
static int operator_priority(ExprOp op)
{
    switch (op)
    {
    case EXPR_OP_POS:
    case EXPR_OP_NEG:
        return 5; // unarne minus
    case EXPR_OP_MUL:
    case EXPR_OP_DIV:
        return 4; // nasobenie a delenie
    case EXPR_OP_ADD:
    case EXPR_OP_SUB:
        return 3; // scitanie a odcitanie
    case EXPR_OP_LT:
    case EXPR_OP_LE:
    case EXPR_OP_GT:
    case EXPR_OP_GE:
        return 2; // porovnavanie
    case EXPR_OP_EQ:
    case EXPR_OP_NE:
        return 1; // rovnost a nerovnost
    default:
        return 0; // nie je bezny operator
    }
}

/* Porovnavacie operatory sa nesmu retazit bez zatvoriek. */
static int is_comparison(ExprOp op)
{
    return op == EXPR_OP_LT || op == EXPR_OP_LE || op == EXPR_OP_GT || op == EXPR_OP_GE || op == EXPR_OP_EQ ||
           op == EXPR_OP_NE;
}

char expression_precedence_relation(ExprOp on_stack, ExprOp incoming)
{
    int old_priority = operator_priority(on_stack);
    int new_priority = operator_priority(incoming);

    // Zatvorky a koniec vyrazu sa v tomto jadre riesia osobitne.
    if (old_priority == 0 || new_priority == 0)
        return '!';

    // Dva porovnavacie operatory bez zatvoriek netvoria platny vyraz.
    if (is_comparison(on_stack) && is_comparison(incoming))
        return '!';

    // Operator s vyssou prioritou ma byt spracovany ako prvy.
    if (old_priority < new_priority)
        return '<';
    if (old_priority > new_priority)
        return '>';

    // Opakovane unarne minus ma pravu asociativitu: --x = -(-x).
    if ((on_stack == EXPR_OP_NEG || on_stack == EXPR_OP_POS) && (incoming == EXPR_OP_NEG || incoming == EXPR_OP_POS))
        return '<';

    // Binarne operatory +, -, *, / su zlava asociativne.
    return '>';
}