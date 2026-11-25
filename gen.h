#ifndef GEN_H
#define GEN_H

#include "ast.h"
#include <stdio.h>

int generate(AstNode *tree, FILE *outs);

#endif