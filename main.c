#include "gen.h"
#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include <stdio.h>

int main(int argc, char *argv[])
{
    FILE *input = stdin;
    if (argc > 1)
    {
        input = fopen(argv[1], "r");
        if (input == NULL)
            return 99;
    }

    Lexer lexer;
    lexer_init(&lexer, input);

    Parser parser;
    parser_init(&parser, &lexer);
    AstNode *program = parser_parse(&parser);
    int rc = parser.error_code;
    parser_free(&parser);
    if (rc == 0 && program == NULL)
        rc = 99;

    SemanticContext semantic;
    bool semantic_ready = false;
    if (rc == 0)
    {
        rc = semantic_init(&semantic);
        semantic_ready = true;
    }
    if (rc == 0)
        rc = semantic_analyze(&semantic, program);
    if (rc == 0)
        rc = generate(program, semantic.global_table, stdout);

    if (semantic_ready)
        semantic_free(&semantic); // az po generate: generator cita global_table
    ast_free(program);

    if (input != stdin)
        fclose(input);
    return rc;
}
