#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "gen.h"
#include <stdio.h>

int main(int argc, char* argv[]) 
{
    FILE *input = stdin;

    if (argc > 1)
    {
        input = fopen(argv[1], "r");
    }

    Lexer lexer;
    lexer_init(&lexer, input);

    Parser parser;
    parser_init(&parser, &lexer);
    AstNode *program = parser_parse(&parser);
    int rc = parser.error_code;
    printf("%i\n", rc);

    SemanticContext semantic;

    if (rc == 0)
        rc = semantic_init(&semantic);
    printf("%i\n", rc);
    if (rc == 0)
        rc = semantic_analyze(&semantic, program);
    printf("%i\n", rc);
    if (rc == 0) 
        rc = generate(program, semantic.global_table, stdout);
    printf("%i\n", rc);
    
    parser_free(&parser);
    semantic_free(&semantic);
    ast_free(program);

    fclose(input);

    return rc;
}