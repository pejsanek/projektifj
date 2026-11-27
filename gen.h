/* Projekt IFJ 2026
 *  Alexander Vanoch (xvanoca00)
 *
 *  Hlavička ku generátoru finálneho kódu, obsahuje rozhranie pre používanie z vonku
 */

#ifndef GEN_H
#define GEN_H

#include "ast.h"
#include "symtable.h"
#include <stdio.h>

int generate(AstNode *tree, SymTable st, FILE *outs);

#endif