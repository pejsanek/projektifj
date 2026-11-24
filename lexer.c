#include "lexer.h"

#include <stdlib.h>
#include <ctype.h>
#include <string.h>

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

//Check char (ascii)
static bool is_letter(int c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

//Check char (num)
static bool is_digit(int c){
    return c >= '0' && c <= '9';
}

//Check id start
static bool is_identifier_start(int c){
    return is_letter(c) || c =='_';
}

//Check id continuity
static bool is_identifier_continue(int c){
    return is_letter(c) || is_digit(c) || c =='_';
}

//keyword identifier
static TokenType keyword_type(const char *word)
{
    if (strcmp(word, "def") == 0) return TOKEN_KW_DEF;
    if (strcmp(word, "do") == 0) return TOKEN_KW_DO;
    if (strcmp(word, "Double") == 0) return TOKEN_KW_DOUBLE;
    if (strcmp(word, "else") == 0) return TOKEN_KW_ELSE;
    if (strcmp(word, "if") == 0) return TOKEN_KW_IF;
    if (strcmp(word, "import") == 0) return TOKEN_KW_IMPORT;
    if (strcmp(word, "Int") == 0) return TOKEN_KW_INT;
    if (strcmp(word, "return") == 0) return TOKEN_KW_RETURN;
    if (strcmp(word, "String") == 0) return TOKEN_KW_STRING;
    if (strcmp(word, "then") == 0) return TOKEN_KW_THEN;
    if (strcmp(word, "Unit") == 0) return TOKEN_KW_UNIT;
    if (strcmp(word, "val") == 0) return TOKEN_KW_VAL;
    if (strcmp(word, "var") == 0) return TOKEN_KW_VAR;
    if (strcmp(word, "while") == 0) return TOKEN_KW_WHILE;
    if (strcmp(word, "Boolean") == 0) return TOKEN_KW_BOOLEAN;
    if (strcmp(word, "case") == 0) return TOKEN_KW_CASE;
    if (strcmp(word, "class") == 0) return TOKEN_KW_CLASS;
    if (strcmp(word, "extension") == 0) return TOKEN_KW_EXTENSION;
    if (strcmp(word, "for") == 0) return TOKEN_KW_FOR;
    if (strcmp(word, "List") == 0) return TOKEN_KW_LIST;
    if (strcmp(word, "match") == 0) return TOKEN_KW_MATCH;
    if (strcmp(word, "type") == 0) return TOKEN_KW_TYPE;

    return TOKEN_IDENTIFIER;
}

//read id/kw
static Token lexer_read_identifier(Lexer *lexer)
{
    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    size_t capacity = 16;
    size_t length = 0;

    char *buffer = malloc(capacity);

    if (buffer == NULL) {
        lexer->has_error = true;

        return token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
    }

    while (is_identifier_continue(lexer->current_char))
    {
        //if needed incr capacity
        if (length + 1 >= capacity){
            capacity *= 2;

            char *new_buffer = realloc(buffer, capacity);

            if (new_buffer == NULL){
                free(buffer);
                lexer->has_error = true;

                 return token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
            }

            buffer = new_buffer;
        }

            //save char and move to next
            buffer[length++] = lexer->current_char;
            lexer_advance(lexer);
    }
        buffer[length] = '\0';

        //underscore only = invalid
        if (length == 1 && buffer[0] == '_'){
            lexer->has_error = true;
            Token token = token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
            
            free(buffer);
            return token;
        }

        TokenType type = keyword_type(buffer);
        Token token = token_create(type, buffer, length, start_line, start_column);
        
        free(buffer);
        return token;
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

    //ID or KW
    if(is_identifier_start(lexer->current_char)) return lexer_read_identifier(lexer);

    //Invalid char
    char invalid_char = (char)lexer->current_char;
    lexer_advance(lexer);

    lexer->has_error = true;

    return token_create(TOKEN_ERROR, &invalid_char, 1,start_line, start_column);
}

