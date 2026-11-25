#include "gen.h"

int generate(AstNode *program, FILE *outs)
{
    if (!program || !outs) return 1;
    if (program.kind != AST_PROGRAM) return 2;
    

}