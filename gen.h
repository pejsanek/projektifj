#ifndef GEN_H
#define GEN_H

#include "ast.h"
#include "symtable.h"
#include <stdio.h>

int generate(AstNode *tree, SymTable st, FILE *outs);

#endif