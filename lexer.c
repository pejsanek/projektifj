#include "lexer.h"

#include <stdlib.h>


//Load next char
static void lexer_advance(Lexer *lexer)
{
    if(lexer->current_char == '\n'){
        lexer->line++;
        lexer->column = 1;
    } else if (lexer->current_char != EOF){
        lexer->column++; 
    }

    lexer->current_char = fgetc(lexer->source);
}

//Create token
static Token token_create(TokenType type, const char *text, size_t length, unsigned int line, unsigned int column)
{
    Token token;

    token.type = type;
    token.length = length;
    token.line = line;
    token.column = column;
    token.lexeme = NULL;

    if(text != NULL && length > 0){
        token.lexeme = malloc(length + 1);

        if(token.lexeme == NULL){
            token.type = TOKEN_ERROR;
            token.length = 0;
            return token;
        }

        for (size_t i = 0; i < length; i++)
        {
            token.lexeme[i] = text[i];
        }

        token.lexeme[length] = '\0';
    }

    return token;
}

//Lexer initialization
void lexer_init(Lexer *lexer, FILE *source)
{
    lexer->source = source;
    lexer->line = 1;
    lexer->column = 1;
    lexer->has_error = false;
    lexer->current_char = fgetc(source);
}

//Free token
void token_free(Token *token)
{
    if(token == NULL) return;

    free(token->lexeme);
    token->lexeme = NULL;
    token->length = 0;
}

//
Token lexer_next_token(Lexer *lexer)
{
    //skip spaces
    while (lexer->current_char == ' '||
            lexer->current_char == '\t' ||
            lexer->current_char == '\r')
    {lexer_advance(lexer);}

    //EOF
    if(lexer->current_char == EOF){
        return token_create(TOKEN_EOF,NULL,0,lexer->line, lexer->column);
    }

    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    //New line
    if(lexer->current_char == '\n'){
        lexer_advance(lexer);

        return token_create(TOKEN_NEWLINE, "\n", 1, start_line, start_column);
    }

    //Invalid char
    char invalid_char = (char)lexer->current_char;
    lexer_advance(lexer);

    lexer->has_error = true;

    return token_create(TOKEN_ERROR, &invalid_char, 1,start_line, start_column);
}

