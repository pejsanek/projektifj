/* Projekt IFJ 2026
 *  Marián Heimlich (xheimlm00)
 *
 *  Nacitava zdrojovy kod a rozpoznava tokeny, klucove slova, literaly, operatory a odsadenie.
 */

#include "lexer.h"

#include <stdlib.h>
#include <string.h>

// Load next char
static void lexer_advance(Lexer *lexer)
{
    if (lexer->current_char == '\n')
    {
        lexer->line++;
        lexer->column = 1;
    }
    else if (lexer->current_char != EOF)
    {
        lexer->column++;
    }

    lexer->current_char = fgetc(lexer->source);
}

// Create token
static Token token_create(TokenType type, const char *text, size_t length, unsigned int line, unsigned int column)
{
    Token token;

    token.type = type;
    token.length = length;
    token.line = line;
    token.column = column;
    token.lexeme = NULL;

    if (text != NULL)
    {
        token.lexeme = malloc(length + 1);

        if (token.lexeme == NULL)
        {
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

// Lexer initialization
void lexer_init(Lexer *lexer, FILE *source)
{
    lexer->source = source;
    lexer->line = 1;
    lexer->column = 1;
    lexer->has_error = false;
    lexer->current_char = fgetc(source);

    lexer->indent_stack[0] = 0;
    lexer->indent_top = 0;
    lexer->pending_dedents = 0;
    lexer->at_line_start = true;
    lexer->line_has_token = false;
    lexer->paren_depth = 0;
    lexer->newline_before_token = false;
}

// Free token
void token_free(Token *token)
{
    if (token == NULL)
        return;

    free(token->lexeme);
    token->lexeme = NULL;
    token->length = 0;
}

// Check char (ascii)
static bool is_letter(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Check char (num)
static bool is_digit(int c)
{
    return c >= '0' && c <= '9';
}

// Check id start
static bool is_identifier_start(int c)
{
    return is_letter(c) || c == '_';
}

// Check id continuity
static bool is_identifier_continue(int c)
{
    return is_letter(c) || is_digit(c) || c == '_';
}

// keyword identifier
static TokenType keyword_type(const char *word)
{
    if (strcmp(word, "def") == 0)
        return TOKEN_KW_DEF;
    if (strcmp(word, "do") == 0)
        return TOKEN_KW_DO;
    if (strcmp(word, "Double") == 0)
        return TOKEN_KW_DOUBLE;
    if (strcmp(word, "else") == 0)
        return TOKEN_KW_ELSE;
    if (strcmp(word, "if") == 0)
        return TOKEN_KW_IF;
    if (strcmp(word, "import") == 0)
        return TOKEN_KW_IMPORT;
    if (strcmp(word, "Int") == 0)
        return TOKEN_KW_INT;
    if (strcmp(word, "return") == 0)
        return TOKEN_KW_RETURN;
    if (strcmp(word, "String") == 0)
        return TOKEN_KW_STRING;
    if (strcmp(word, "then") == 0)
        return TOKEN_KW_THEN;
    if (strcmp(word, "Unit") == 0)
        return TOKEN_KW_UNIT;
    if (strcmp(word, "val") == 0)
        return TOKEN_KW_VAL;
    if (strcmp(word, "var") == 0)
        return TOKEN_KW_VAR;
    if (strcmp(word, "while") == 0)
        return TOKEN_KW_WHILE;
    if (strcmp(word, "Boolean") == 0)
        return TOKEN_KW_BOOLEAN;
    if (strcmp(word, "case") == 0)
        return TOKEN_KW_CASE;
    if (strcmp(word, "class") == 0)
        return TOKEN_KW_CLASS;
    if (strcmp(word, "extension") == 0)
        return TOKEN_KW_EXTENSION;
    if (strcmp(word, "for") == 0)
        return TOKEN_KW_FOR;
    if (strcmp(word, "List") == 0)
        return TOKEN_KW_LIST;
    if (strcmp(word, "match") == 0)
        return TOKEN_KW_MATCH;
    if (strcmp(word, "type") == 0)
        return TOKEN_KW_TYPE;

    return TOKEN_IDENTIFIER;
}

// read id/kw
static Token lexer_read_identifier(Lexer *lexer)
{
    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    size_t capacity = 16;
    size_t length = 0;

    char *buffer = malloc(capacity);

    if (buffer == NULL)
    {
        lexer->has_error = true;

        return token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
    }

    while (is_identifier_continue(lexer->current_char))
    {
        // if needed incr capacity
        if (length + 1 >= capacity)
        {
            capacity *= 2;

            char *new_buffer = realloc(buffer, capacity);

            if (new_buffer == NULL)
            {
                free(buffer);
                lexer->has_error = true;

                return token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
            }

            buffer = new_buffer;
        }

        // save char and move to next
        buffer[length++] = lexer->current_char;
        lexer_advance(lexer);
    }
    buffer[length] = '\0';

    // underscore only = invalid
    if (length == 1 && buffer[0] == '_')
    {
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

// next char preview
static int lexer_peek(Lexer *lexer)
{

    int c = fgetc(lexer->source);

    if (c != EOF)
        ungetc(c, lexer->source);

    return c;
}

static bool lexer_append(Lexer *lexer, char **buffer, size_t *length, size_t *capacity)
{

    if (*length + 1 >= *capacity)
    {
        size_t new_capacity = *capacity * 2;
        char *new_buffer = realloc(*buffer, new_capacity);

        if (new_buffer == NULL)
            return false;

        *buffer = new_buffer;
        *capacity = new_capacity;
    }

    (*buffer)[(*length)++] = lexer->current_char;
    lexer_advance(lexer);

    return true;
}

static bool lexer_read_digits(Lexer *lexer, char **buffer, size_t *length, size_t *capacity)
{
    if (!is_digit(lexer->current_char))
        return false;

    while (is_digit(lexer->current_char))
    {
        if (!lexer_append(lexer, buffer, length, capacity))
            return false;

        if (lexer->current_char == '_')
        {
            if (!lexer_append(lexer, buffer, length, capacity))
                return false;

            if (!is_digit(lexer->current_char))
                return false;
        }
    }

    return true;
}

// read int || double
static Token lexer_read_number(Lexer *lexer)
{
    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    size_t capacity = 16;
    size_t length = 0;

    TokenType type = TOKEN_INT_LITERAL;

    char *buffer = malloc(capacity);

    if (buffer == NULL)
        goto error;

    // int part
    if (is_digit(lexer->current_char))
    {
        if (!lexer_read_digits(lexer, &buffer, &length, &capacity))
            goto error;
    }

    // decimal part
    if (lexer->current_char == '.' && is_digit(lexer_peek(lexer)))
    {
        type = TOKEN_DOUBLE_LITERAL;

        if (!lexer_append(lexer, &buffer, &length, &capacity))
            goto error;

        if (!lexer_read_digits(lexer, &buffer, &length, &capacity))
            goto error;
    }

    // exponent
    if (lexer->current_char == 'e' || lexer->current_char == 'E')
    {
        type = TOKEN_DOUBLE_LITERAL;

        if (!lexer_append(lexer, &buffer, &length, &capacity))
            goto error;

        // optional exponent sign
        if (lexer->current_char == '+' || lexer->current_char == '-')
        {

            if (!lexer_append(lexer, &buffer, &length, &capacity))
                goto error;
        }

        if (!lexer_read_digits(lexer, &buffer, &length, &capacity))
            goto error;
    }

    // optional double suffix
    if (type == TOKEN_DOUBLE_LITERAL && (lexer->current_char == 'd' || lexer->current_char == 'D'))
    {
        if (!lexer_append(lexer, &buffer, &length, &capacity))
            goto error;
    }

    // nonzero int cant start with 0
    if (type == TOKEN_INT_LITERAL && buffer[0] == '0')
    {
        for (size_t i = 1; i < length; i++)
        {
            if (buffer[i] != '0' && buffer[i] != '_')
                goto error;
        }
    }

    // invalid chars after num
    if (is_identifier_continue(lexer->current_char))
        goto error;

    buffer[length] = '\0';

    Token token = token_create(type, buffer, length, start_line, start_column);

    free(buffer);
    return token;

error:
    free(buffer);
    lexer->has_error = true;
    return token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
}

// read operators
static Token lexer_read_operator(Lexer *lexer)
{
    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    TokenType type;
    char text[3] = {0};
    size_t length = 1;

    text[0] = lexer->current_char;
    lexer_advance(lexer);

    switch (text[0])
    {
    case '+':
        type = TOKEN_PLUS;
        break;
    case '-':
        type = TOKEN_MINUS;
        break;
    case '*':
        type = TOKEN_MULTIPLY;
        break;
    case '/':
        type = TOKEN_DIVIDE;
        break;

    case '(':
        type = TOKEN_LPAREN;
        break;
    case ')':
        type = TOKEN_RPAREN;
        break;
    case ',':
        type = TOKEN_COMMA;
        break;
    case ';':
        type = TOKEN_SEMICOLON;
        break;
    case ':':
        type = TOKEN_COLON;
        break;
    case '.':
        type = TOKEN_DOT;
        break;
    case '@':
        type = TOKEN_AT;
        break;

    case '=':
        type = TOKEN_ASSIGN;

        if (lexer->current_char == '=')
            type = TOKEN_EQUAL;

        break;

    case '<':
        type = TOKEN_LESS;

        if (lexer->current_char == '=')
            type = TOKEN_LESS_EQUAL;

        break;

    case '>':
        type = TOKEN_GREATER;

        if (lexer->current_char == '=')
            type = TOKEN_GREATER_EQUAL;

        break;

    case '!':
        if (lexer->current_char == '=')
            type = TOKEN_NOT_EQUAL;
        else
            type = TOKEN_ERROR;

        break;

    default:
        type = TOKEN_ERROR;
        break;
    }

    // more char operators
    if (type == TOKEN_EQUAL || type == TOKEN_NOT_EQUAL || type == TOKEN_LESS_EQUAL || type == TOKEN_GREATER_EQUAL)
    {
        text[length++] = lexer->current_char;
        lexer_advance(lexer);
    }

    if (type == TOKEN_ERROR)
        lexer->has_error = true;

    return token_create(type, text, length, start_line, start_column);
}

// read string and multiline string
static Token lexer_read_string(Lexer *lexer)
{
    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    size_t capacity = 16;
    size_t length = 0;

    TokenType type = TOKEN_STRING_LITERAL;

    char *buffer = malloc(capacity);

    if (buffer == NULL)
        goto error;

    // skip opening quote
    lexer_advance(lexer);

    // empty or multiline string
    if (lexer->current_char == '"')
    {
        lexer_advance(lexer);

        if (lexer->current_char == '"')
        {
            type = TOKEN_MULTILINE_STRING_LITERAL;
            lexer_advance(lexer);
        }
        else
        {
            goto success;
        }
    }

    // multiline string
    if (type == TOKEN_MULTILINE_STRING_LITERAL)
    {
        int quotes = 0;

        while (lexer->current_char != EOF)
        {
            if (lexer->current_char == '"')
                quotes++;
            else
                quotes = 0;

            if (!lexer_append(lexer, &buffer, &length, &capacity))
                goto error;

            // closing triple quotes
            if (quotes == 3)
            {
                length -= 3;
                goto success;
            }
        }

        goto error;
    }

    // normal string
    while (lexer->current_char != '"')
    {

        if (lexer->current_char == EOF || lexer->current_char == '\n')
            goto error;

        if (lexer->current_char == '\\')
        {
            lexer_advance(lexer);

            char escaped;

            switch (lexer->current_char)
            {
            case 'n':
                escaped = '\n';
                break;
            case 'r':
                escaped = '\r';
                break;
            case 't':
                escaped = '\t';
                break;
            case '"':
                escaped = '"';
                break;
            case '\\':
                escaped = '\\';
                break;

            default:
                goto error;
            }

            if (!lexer_append(lexer, &buffer, &length, &capacity))
                goto error;

            buffer[length - 1] = escaped;
        }
        else
        {
            if (!lexer_append(lexer, &buffer, &length, &capacity))
                goto error;
        }
    }

    // skip closing quote
    lexer_advance(lexer);

success:
    buffer[length] = '\0';

    Token token = token_create(type, buffer, length, start_line, start_column);

    free(buffer);
    return token;

error:
    free(buffer);
    lexer->has_error = true;

    return token_create(TOKEN_ERROR, NULL, 0, start_line, start_column);
}

// skip block comments
static bool lexer_skip_block_comment(Lexer *lexer, bool *multiline)
{
    int depth = 1;
    *multiline = false;

    // skip "/*"
    lexer_advance(lexer);
    lexer_advance(lexer);

    while (depth > 0)
    {
        if (lexer->current_char == EOF)
            return false;

        if (lexer->current_char == '\n')
            *multiline = true;

        // opening nested comment
        if (lexer->current_char == '/' && lexer_peek(lexer) == '*')
        {

            depth++;
            lexer_advance(lexer);
            lexer_advance(lexer);
        }

        // Closing comment
        else if (lexer->current_char == '*' && lexer_peek(lexer) == '/')
        {

            depth--;
            lexer_advance(lexer);
            lexer_advance(lexer);
        }

        else
        {
            lexer_advance(lexer);
        }
    }

    return true;
}

static TokenType lexer_check_indent(Lexer *lexer, unsigned int indent)
{
    unsigned int current = lexer->indent_stack[lexer->indent_top];

    // INDENT
    if (indent > current)
    {
        if (lexer->indent_top >= 255)
            return TOKEN_ERROR;

        lexer->indent_stack[++lexer->indent_top] = indent;
        return TOKEN_INDENT;
    }

    // DEDENT
    while (indent < lexer->indent_stack[lexer->indent_top])
    {
        lexer->indent_top--;
        lexer->pending_dedents++;
    }

    // Invalid indentation
    if (indent != lexer->indent_stack[lexer->indent_top])
        return TOKEN_ERROR;

    if (lexer->pending_dedents > 0)
    {
        lexer->pending_dedents--;
        return TOKEN_DEDENT;
    }

    return TOKEN_EOF;
}

Token lexer_next_token(Lexer *lexer)
{
    lexer->newline_before_token = false;
restart:
    // remaining dedent tokens
    if (lexer->pending_dedents > 0)
    {
        lexer->pending_dedents--;

        return token_create(TOKEN_DEDENT, NULL, 0, lexer->line, lexer->column);
    }

    unsigned int indent = 0;
    bool has_tab = false;

    // count indentation
    if (lexer->at_line_start)
    {
        while (lexer->current_char == ' ' || lexer->current_char == '\t')
        {

            if (lexer->current_char == ' ')
                indent++;
            else
                has_tab = true;

            lexer_advance(lexer);
        }
    }

    // skip spaces and comments
    while (1)
    {
        // skip whitespace
        while (lexer->current_char == ' ' || lexer->current_char == '\t' || lexer->current_char == '\r')
        {
            lexer_advance(lexer);
        }

        // line comment
        if (lexer->current_char == '/' && lexer_peek(lexer) == '/')
        {

            while (lexer->current_char != '\n' && lexer->current_char != EOF)
            {
                lexer_advance(lexer);
            }

            break;
        }

        // block comment
        if (lexer->current_char == '/' && lexer_peek(lexer) == '*')
        {

            unsigned int line = lexer->line;
            unsigned int column = lexer->column;

            bool multiline;

            if (!lexer_skip_block_comment(lexer, &multiline))
            {
                lexer->has_error = true;

                return token_create(TOKEN_ERROR, NULL, 0, line, column);
            }

            // multiline block comment
            if (multiline)
            {

                while (lexer->current_char == ' ' || lexer->current_char == '\t' || lexer->current_char == '\r')
                {
                    lexer_advance(lexer);
                }

                if (lexer->current_char != '\n' && lexer->current_char != EOF)
                {
                    lexer->has_error = true;

                    return token_create(TOKEN_ERROR, NULL, 0, lexer->line, lexer->column);
                }

                break;
            }

            continue;
        }

        break;
    }

    // EOF
    if (lexer->current_char == EOF)
    {

        if (lexer->line_has_token && lexer->paren_depth == 0)
        {
            lexer->line_has_token = false;

            return token_create(TOKEN_NEWLINE, "\n", 1, lexer->line, lexer->column);
        }

        if (lexer->indent_top > 0)
        {
            lexer->indent_top--;

            return token_create(TOKEN_DEDENT, NULL, 0, lexer->line, lexer->column);
        }

        return token_create(TOKEN_EOF, NULL, 0, lexer->line, lexer->column);
    }

    unsigned int start_line = lexer->line;
    unsigned int start_column = lexer->column;

    // New line
    if (lexer->current_char == '\n')
    {
        lexer_advance(lexer);
        lexer->at_line_start = true;

        if (lexer->paren_depth > 0)
            lexer->newline_before_token = true;
        if (lexer->paren_depth > 0 || !lexer->line_has_token)
            goto restart;

        lexer->line_has_token = false;

        return token_create(TOKEN_NEWLINE, "\n", 1, start_line, start_column);
    }

    // Indentation
    if (lexer->at_line_start)
    {
        lexer->at_line_start = false;

        if (has_tab || (lexer->paren_depth > 0 && indent <= lexer->indent_stack[lexer->indent_top]))
            goto indent_error;

        if (lexer->paren_depth == 0)
        {
            TokenType type = lexer_check_indent(lexer, indent);

            if (type == TOKEN_ERROR)
                goto indent_error;

            if (type != TOKEN_EOF)
                return token_create(type, NULL, 0, start_line, start_column);
        }
    }

    lexer->line_has_token = true;

    // ID or KW
    if (is_identifier_start(lexer->current_char))
        return lexer_read_identifier(lexer);

    // Numbers
    if (is_digit(lexer->current_char) || (lexer->current_char == '.' && is_digit(lexer_peek(lexer))))
    {
        return lexer_read_number(lexer);
    }

    // String
    if (lexer->current_char == '"')
        return lexer_read_string(lexer);

    // Operators
    Token token = lexer_read_operator(lexer);

    if (token.type == TOKEN_LPAREN)
        lexer->paren_depth++;
    else if (token.type == TOKEN_RPAREN && lexer->paren_depth > 0)
        lexer->paren_depth--;

    return token;

indent_error:
    lexer->has_error = true;
    lexer->pending_dedents = 0;

    return token_create(TOKEN_ERROR, NULL, 0, lexer->line, lexer->column);
}
