#include "parser.h"
#include "expression.h"
#include <stdlib.h>
#include <string.h>

/*
 * Ulozi prvu chybu, ktoru parser zisti.
 * Ak uz je chyba nastavena, neprepisujeme ju dalsou chybou.
 */
static void set_error(Parser *p, ParserResult code)
{
    if (p && p->error_code == PARSER_OK)
        p->error_code = code;
}

/*
 * Pripravi parser na spracovanie vstupneho programu.
 * Nacita prvy token z lexeru a nastavi pociatocny stav.
 */
void parser_init(Parser *p, Lexer *lexer)
{
    // Ak parser neexistuje, nemame s cim pracovat.
    if (!p)
        return;
    p->lexer = lexer;
    p->current = (Token){0};
    p->error_code = PARSER_OK;
    p->initialized = false;
    // Neplatny lexer je interna chyba, preto ukoncime inicializaciu.
    if (!lexer)
    {
        set_error(p, PARSER_INTERNAL_ERROR);
        return;
    }
    // Vyziadame dalsi token od lexikalneho analyzatora.
    p->current = lexer_next_token(lexer);
    p->initialized = true;
    // Lexikalnu chybu odovzdame dalej; parser ju nesmie zamienat so syntaxou.
    if (p->current.type == TOKEN_ERROR || lexer->has_error)
        set_error(p, PARSER_LEX_ERROR);
}

/*
 * Presunie parser na dalsi token.
 * Pred nacitanim noveho tokenu uvolni pamat stareho tokenu.
 */
void parser_advance(Parser *p)
{
    if (!p || !p->initialized || p->error_code != PARSER_OK)
        return;
    // Pred posunom alebo ukoncenim uvolnime text aktualneho tokenu.
    token_free(&p->current);
    // Vyziadame dalsi token od lexikalneho analyzatora.
    p->current = lexer_next_token(p->lexer);
    // Lexikalnu chybu odovzdame dalej; parser ju nesmie zamienat so syntaxou.
    if (p->current.type == TOKEN_ERROR || p->lexer->has_error)
        set_error(p, PARSER_LEX_ERROR);
}

/*
 * Overi, ci aktualny token ma ocakavany typ.
 * Pri zhode sa posunie dalej, pri nezhode nahlasi syntakticku chybu.
 */
bool parser_expect(Parser *p, TokenType type)
{
    if (!p || !p->initialized || p->error_code != PARSER_OK)
        return false;
    // Ak token nesedi, spracovanie aktualneho pravidla sa nepodarilo.
    if (p->current.type != type)
    {
        set_error(p, PARSER_SYNTAX_ERROR);
        return false;
    }
    parser_advance(p);
    return p->error_code == PARSER_OK;
}

/*
 * Vytvori novy uzol syntaktickeho stromu (AST).
 * Polohu uzla preberie z aktualneho tokenu.
 */
static AstNode *make_node(Parser *p, AstKind kind)
{
    AstNode *node = ast_new(kind, p->current.line, p->current.column);
    if (!node)
        set_error(p, PARSER_INTERNAL_ERROR);
    return node;
}

/*
 * Skontroluje identifikator a skopiruje jeho nazov.
 * Kopia zostane platna aj po uvolneni tokenu lexeru.
 */
static char *copy_name(Parser *p)
{
    // Tu musi byt platny identifikator so spravnym textom.
    if (p->current.type != TOKEN_IDENTIFIER || !p->current.lexeme)
    {
        set_error(p, PARSER_SYNTAX_ERROR);
        return NULL;
    }
    char *name = ast_copy_string(p->current.lexeme);
    if (!name)
        set_error(p, PARSER_INTERNAL_ERROR);
    return name;
}

/*
 * Preskoci prazdne logicke riadky.
 * Zastavi sa na prvom tokene, ktory nie je NEWLINE.
 */
static void skip_newlines(Parser *p)
{
    while (p->error_code == PARSER_OK && p->current.type == TOKEN_NEWLINE)
        parser_advance(p);
}

/*
 * Pripoji AST uzol na koniec jednosmerneho zoznamu.
 * Pouziva sa pre funkcie, parametre aj prikazy v bloku.
 */
static void append(AstNode **first, AstNode **last, AstNode *node)
{
    if (!node)
        return;
    if (*last)
        (*last)->next = node;
    else
        *first = node;
    *last = node;
}

/*
 * Rozpozna povoleny zapis datoveho typu.
 * Vysledny typ ulozi do premennej, ktoru dostane cez ukazovatel.
 */
static bool parse_type(Parser *p, AstType *type)
{
    // Podla druhu tokenu rozhodneme, aku syntakticku konstrukciu mame.
    switch (p->current.type)
    {
    case TOKEN_KW_INT:
        *type = AST_TYPE_INT;
        break;
    case TOKEN_KW_DOUBLE:
        *type = AST_TYPE_DOUBLE;
        break;
    case TOKEN_KW_STRING:
        *type = AST_TYPE_STRING;
        break;
    case TOKEN_KW_UNIT:
        *type = AST_TYPE_UNIT;
        break;
    default:
        set_error(p, PARSER_SYNTAX_ERROR);
        return false;
    }
    parser_advance(p);
    return p->error_code == PARSER_OK;
}

/* Jeden jednoduchy term. Zlozene vyrazy musi doplnit clen parsera
 * precedencnou analyzou podla vlastnej tabulky. */

/*
 * Spracuje jednoduchu hodnotu, napr. literal alebo identifikator.
 * Zlozite vyrazy s operatormi tu este nie su podporovane.
 */
static AstNode *parse_term(Parser *p)
{
    AstNode *node = NULL;
    // Podla druhu tokenu rozhodneme, aku syntakticku konstrukciu mame.
    switch (p->current.type)
    {
    // Ciselne a retazcove literaly vytvaraju uzly s hodnotou tokenu.
    case TOKEN_INT_LITERAL:
    case TOKEN_DOUBLE_LITERAL:
    case TOKEN_STRING_LITERAL:
    case TOKEN_MULTILINE_STRING_LITERAL:
        node = make_node(p, AST_LITERAL);
        if (!node)
            return NULL;
        node->as.literal.token_type = p->current.type;
        node->as.literal.text = ast_copy_string(p->current.lexeme ? p->current.lexeme : "");
        if (!node->as.literal.text)
            set_error(p, PARSER_INTERNAL_ERROR);
        parser_advance(p);
        break;
    // Identifikator moze predstavovat premennu alebo zaciatok volania funkcie.
    case TOKEN_IDENTIFIER:
        node = make_node(p, AST_IDENTIFIER);
        if (!node)
            return NULL;
        node->as.identifier.name = copy_name(p);
        parser_advance(p);
        break;
    // Kulate zatvorky v tomto zaklade reprezentuju literal Unit ().
    case TOKEN_LPAREN:
        /* Literal Unit () - nie je to vseobecne uzatvorkovanie vyrazu. */
        node = make_node(p, AST_LITERAL);
        if (!node)
            return NULL;
        node->as.literal.token_type = TOKEN_LPAREN;
        node->as.literal.text = ast_copy_string("()");
        if (!node->as.literal.text)
            set_error(p, PARSER_INTERNAL_ERROR);
        parser_advance(p);
        if (!parser_expect(p, TOKEN_RPAREN))
        {
            ast_free(node);
            return NULL;
        }
        break;
    default:
        set_error(p, PARSER_SYNTAX_ERROR);
        return NULL;
    }
    if (p->error_code != PARSER_OK)
    {
        ast_free(node);
        return NULL;
    }
    return node;
}

/* AI pomoc: rozpoznanie kvalifikovaneho volania kniznice ifj26.
 * Navrh: oprav kompatibilitu parsera s AST a semantikou vetvy generator.
 * Semantika registruje vstavane funkcie pod kratkym nazvom, preto
 * ifj26.print(...) reprezentujeme ako AST_CALL s nazvom print.
 * Vlastnictvo vstupneho name prebera tato funkcia. */
static char *parse_builtin_qualified_name(Parser *p, char *name)
{
    if (p->current.type != TOKEN_DOT)
        return name;

    if (strcmp(name, "ifj26") != 0) {
        set_error(p, PARSER_SYNTAX_ERROR);
        free(name);
        return NULL;
    }
    parser_advance(p); // preskocime bodku
    free(name);
    if (p->error_code != PARSER_OK)
        return NULL;
    name = copy_name(p);
    if (!name)
        return NULL;
    parser_advance(p);
    if (p->error_code != PARSER_OK) {
        free(name);
        return NULL;
    }
    if (p->current.type != TOKEN_LPAREN) {
        free(name);
        set_error(p, PARSER_SYNTAX_ERROR);
        return NULL;
    }
    return name;
}

/* Zakladne volanie funkcie: argumenty mozu byt iba termy. */

/*
 * Spracuje volanie funkcie po precitani jej nazvu.
 * Argumenty v zakladnom IFJ26 tvoria iba jednoduche termy.
 */
static AstNode *parse_call_after_name(Parser *p, char *name,
                                      unsigned int line, unsigned int column)
{
    AstNode *call = ast_new(AST_CALL, line, column);
    if (!call)
    {
        free(name);
        set_error(p, PARSER_INTERNAL_ERROR);
        return NULL;
    }
    call->as.call.name = name;
    if (!parser_expect(p, TOKEN_LPAREN))
        goto fail;
    AstNode *last = NULL;
    // Ak zoznam nie je prazdny, postupne citame jeho polozky.
    if (p->current.type != TOKEN_RPAREN)
    {
        while (p->error_code == PARSER_OK)
        {
            AstNode *arg = parse_term(p);
            if (!arg)
                goto fail;
            append(&call->as.call.args, &last, arg);
            // Ak nie je ciarka, zoznam argumentov alebo parametrov sa skoncil.
            if (p->current.type != TOKEN_COMMA)
                break;
            parser_advance(p);
            if (p->current.type == TOKEN_RPAREN)
            {
                /* Koncova ciarka je platna iba pri oddelenom konci riadka.
                 * Toto musi rozlisit lexer alebo rozsirenie rozhrania tokenov. */
                set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
        }
    }
    if (!parser_expect(p, TOKEN_RPAREN))
        goto fail;
    return call;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(call);
    return NULL;
}

/* Spracovanie celych vyrazov s rozlisenim samostatnych volani funkcii. */

/*
 * Spracuje hodnotu napravo od priradenia alebo pri return.
 * Rozlisuje volanie funkcie alebo cely vyraz pomocou Expression.
 */
static AstNode *parse_value(Parser *p)
{
    // Vyraz moze zacat cislom, retazcom, zatvorkou alebo unarnym operatorom.
    if (p->current.type != TOKEN_IDENTIFIER)
        return expression_parse(p);

    // Pri identifikatore najprv rozlisime volanie funkcie a premennu.
    unsigned int line = p->current.line, column = p->current.column;
    char *name = copy_name(p);
    if (!name)
        return NULL;
    parser_advance(p);
    if (p->error_code != PARSER_OK) {
        free(name);
        return NULL;
    }

    name = parse_builtin_qualified_name(p, name);
    if (!name)
        return NULL;
    if (p->current.type == TOKEN_LPAREN)
        return parse_call_after_name(p, name, line, column);

    AstNode *node = ast_new(AST_IDENTIFIER, line, column);
    if (!node) {
        free(name);
        set_error(p, PARSER_INTERNAL_ERROR);
        return NULL;
    }
    node->as.identifier.name = name;
    // Pokracovanie ako x + 3 alebo x >= 10 spracuje Expression.
    return expression_parse_from_prefix(p, node);
}

/* Prikaz musi skoncit pred koncom riadka, bodkociarkou alebo koncom bloku. */

/*
 * Overi, ci je prikaz spravne ukonceny.
 * Povoleny je koniec riadka, bodkociarka, koniec bloku alebo EOF.
 */
static bool end_of_statement(Parser *p)
{
    // Podla druhu tokenu rozhodneme, aku syntakticku konstrukciu mame.
    switch (p->current.type)
    {
    case TOKEN_NEWLINE:
    case TOKEN_SEMICOLON:
    case TOKEN_DEDENT:
    case TOKEN_EOF:
        return true;
    default:
        set_error(p, PARSER_SYNTAX_ERROR);
        return false;
    }
}

/*
 * Spracuje jeden odsadeny blok prikazov.
 * Prikazy pridava do zoznamu az po precitani tokenu DEDENT.
 */
static AstNode *parse_block(Parser *p);

/*
 * Spracuje deklaraciu premennej cez val alebo var.
 * Ulozi nazov, pripadny typ a inicializacnu hodnotu do AST.
 */
static AstNode *parse_declaration(Parser *p)
{
    bool mutable = p->current.type == TOKEN_KW_VAR;
    AstNode *node = make_node(p, AST_VAR_DECL);
    if (!node)
        return NULL;
    node->as.var_decl.is_mutable = mutable;
    parser_advance(p);
    node->as.var_decl.name = copy_name(p);
    if (!node->as.var_decl.name || !parser_expect(p, TOKEN_IDENTIFIER))
        goto fail;
    // Dvojbodka oznamuje explicitne zapisany datovy typ.
    if (p->current.type == TOKEN_COLON)
    {
        parser_advance(p);
        node->as.var_decl.has_type = true;
        if (!parse_type(p, &node->as.var_decl.declared_type))
            goto fail;
    }
    // Za deklaraciou alebo hlavickou funkcie ocakavame znak rovna sa.
    if (!parser_expect(p, TOKEN_ASSIGN))
        goto fail;
    node->as.var_decl.initializer = parse_value(p);
    if (!node->as.var_decl.initializer || !end_of_statement(p))
        goto fail;
    return node;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(node);
    return NULL;
}

/*
 * Spracuje prikaz return.
 * Navratova hodnota moze byt pritomna, ale nemusi.
 */
static AstNode *parse_return_statement(Parser *p)
{
    AstNode *node = make_node(p, AST_RETURN);
    if (!node)
        return NULL;
    parser_advance(p);
    if (p->current.type != TOKEN_NEWLINE && p->current.type != TOKEN_SEMICOLON &&
        p->current.type != TOKEN_DEDENT && p->current.type != TOKEN_EOF)
    {
        node->as.return_stmt.value = parse_value(p);
        if (!node->as.return_stmt.value || !end_of_statement(p))
        {
            ast_free(node);
            return NULL;
        }
    }
    return node;
}

/*
 * Spracuje podmienku if s vetvami then a else.
 * V zakladnej verzii IFJ26 je vetva else povinna.
 */
static AstNode *parse_if_statement(Parser *p)
{
    AstNode *node = make_node(p, AST_IF);
    if (!node)
        return NULL;
    parser_advance(p);
    node->as.if_stmt.condition = parse_value(p);
    if (!node->as.if_stmt.condition || !parser_expect(p, TOKEN_KW_THEN) ||
        !parser_expect(p, TOKEN_NEWLINE))
        goto fail;
    node->as.if_stmt.then_block = parse_block(p);
    if (!node->as.if_stmt.then_block || !parser_expect(p, TOKEN_KW_ELSE) ||
        !parser_expect(p, TOKEN_NEWLINE))
        goto fail;
    node->as.if_stmt.else_block = parse_block(p);
    if (!node->as.if_stmt.else_block)
        goto fail;
    return node;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(node);
    return NULL;
}

/*
 * Spracuje cyklus while.
 * Za klucovym slovom do nasleduje odsadeny blok prikazov.
 */
static AstNode *parse_while_statement(Parser *p)
{
    AstNode *node = make_node(p, AST_WHILE);
    if (!node)
        return NULL;
    parser_advance(p);
    node->as.while_stmt.condition = parse_value(p);
    if (!node->as.while_stmt.condition || !parser_expect(p, TOKEN_KW_DO) ||
        !parser_expect(p, TOKEN_NEWLINE))
        goto fail;
    node->as.while_stmt.body = parse_block(p);
    if (!node->as.while_stmt.body)
        goto fail;
    return node;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(node);
    return NULL;
}

/*
 * Rozlisi priradenie a samostatny prikaz zacinajuci identifikatorom.
 * Podla nasledujuceho tokenu vytvori prislusny AST uzol.
 */
static AstNode *parse_identifier_statement(Parser *p)
{
    unsigned int line = p->current.line, column = p->current.column;
    char *name = copy_name(p);
    if (!name)
        return NULL;
    parser_advance(p);
    // Rovnako zapisany identifikator s = znamena priradenie.
    if (p->current.type == TOKEN_ASSIGN)
    {
        AstNode *node = ast_new(AST_ASSIGN, line, column);
        if (!node)
        {
            free(name);
            set_error(p, PARSER_INTERNAL_ERROR);
            return NULL;
        }
        node->as.assign.name = name;
        parser_advance(p);
        node->as.assign.value = parse_value(p);
        if (!node->as.assign.value || !end_of_statement(p))
        {
            ast_free(node);
            return NULL;
        }
        return node;
    }
    name = parse_builtin_qualified_name(p, name);
    if (!name)
        return NULL;
    AstNode *expr = NULL;
    // Lava zatvorka po nazve obvykle zacina zoznam argumentov.
    if (p->current.type == TOKEN_LPAREN)
        expr = parse_call_after_name(p, name, line, column);
    else
    {
        expr = ast_new(AST_IDENTIFIER, line, column);
        if (!expr)
        {
            free(name);
            set_error(p, PARSER_INTERNAL_ERROR);
            return NULL;
        }
        expr->as.identifier.name = name;
        // Samostatny identifikator moze pokracovat operatorom.
        expr = expression_parse_from_prefix(p, expr);
    }
    if (!expr)
        return NULL;
    AstNode *stmt = ast_new(AST_EXPR_STMT, line, column);
    if (!stmt)
    {
        ast_free(expr);
        set_error(p, PARSER_INTERNAL_ERROR);
        return NULL;
    }
    stmt->as.expr_stmt.expression = expr;
    if (!end_of_statement(p))
    {
        ast_free(stmt);
        return NULL;
    }
    return stmt;
}

/*
 * Vyberie spracovanie prikazu podla aktualneho tokenu.
 * Napriklad val/var znamena deklaraciu a while znamena cyklus.
 */
static AstNode *parse_statement(Parser *p)
{
    // Podla druhu tokenu rozhodneme, aku syntakticku konstrukciu mame.
    switch (p->current.type)
    {
    case TOKEN_KW_VAL:
    case TOKEN_KW_VAR:
        return parse_declaration(p);
    case TOKEN_KW_RETURN:
        return parse_return_statement(p);
    case TOKEN_KW_IF:
        return parse_if_statement(p);
    case TOKEN_KW_WHILE:
        return parse_while_statement(p);
    // Identifikator moze predstavovat premennu alebo zaciatok volania funkcie.
    case TOKEN_IDENTIFIER:
        return parse_identifier_statement(p);
    default:
    {
        AstNode *expr = parse_value(p);
        if (!expr)
            return NULL;
        AstNode *stmt = ast_new(AST_EXPR_STMT, expr->location.line, expr->location.column);
        if (!stmt)
        {
            ast_free(expr);
            set_error(p, PARSER_INTERNAL_ERROR);
            return NULL;
        }
        stmt->as.expr_stmt.expression = expr;
        if (!end_of_statement(p))
        {
            ast_free(stmt);
            return NULL;
        }
        return stmt;
    }
    }
}

/*
 * Spracuje jeden odsadeny blok prikazov.
 * Prikazy pridava do zoznamu az po precitani tokenu DEDENT.
 */
static AstNode *parse_block(Parser *p)
{
    AstNode *block = make_node(p, AST_BLOCK);
    if (!block)
        return NULL;
    if (!parser_expect(p, TOKEN_INDENT))
        goto fail;
    AstNode *last = NULL;
    skip_newlines(p);
    while (p->error_code == PARSER_OK && p->current.type != TOKEN_DEDENT &&
           p->current.type != TOKEN_EOF)
    {
        AstNode *stmt = parse_statement(p);
        if (!stmt)
            goto fail;
        append(&block->as.block.statements, &last, stmt);
        //if a while koncia vlastnym blokom: NEWLINE aj DEDENT uz spotreboval vnoreny blok
        bool ends_with_block = stmt->kind == AST_IF || stmt->kind == AST_WHILE;
        // Bodkociarka oddeluje prikazy zapisane na jednom logickom riadku.
        if (p->current.type == TOKEN_SEMICOLON)
        {
            parser_advance(p);
            /* Za strednikom musi byt dalsi prikaz na tom istom riadku. */
            if (p->current.type == TOKEN_NEWLINE || p->current.type == TOKEN_DEDENT ||
                p->current.type == TOKEN_EOF)
            {
                set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
        }
        else if (p->current.type == TOKEN_NEWLINE)
        {
            skip_newlines(p);
        }
        else if (!ends_with_block && p->current.type != TOKEN_DEDENT && p->current.type != TOKEN_EOF)
        {
            set_error(p, PARSER_SYNTAX_ERROR);
            goto fail;
        }
    }
    // Prazdny blok nie je podla specifikacie IFJ26 dovoleny.
    if (!block->as.block.statements || !parser_expect(p, TOKEN_DEDENT))
        goto fail;
    return block;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(block);
    return NULL;
}

/*
 * Precita parameter funkcie, teda jeho nazov a datovy typ.
 * Vysledok sa ulozi do samostatneho AST uzla.
 */
static AstNode *parse_parameter(Parser *p)
{
    AstNode *node = make_node(p, AST_PARAMETER);
    if (!node)
        return NULL;
    node->as.parameter.name = copy_name(p);
    if (!node->as.parameter.name || !parser_expect(p, TOKEN_IDENTIFIER) ||
        !parser_expect(p, TOKEN_COLON) || !parse_type(p, &node->as.parameter.type))
    {
        ast_free(node);
        return NULL;
    }
    return node;
}

/*
 * Spracuje hlavicku a telo jednej funkcie.
 * Podporuje typ navratovej hodnoty a jednoduche alebo blokove telo.
 */
static AstNode *parse_function(Parser *p, bool is_main)
{
    AstNode *func = make_node(p, AST_FUNCTION);
    if (!func)
        return NULL;
    func->as.function.is_main = is_main;
    if (!parser_expect(p, TOKEN_KW_DEF))
        goto fail;
    func->as.function.name = copy_name(p);
    if (!func->as.function.name || !parser_expect(p, TOKEN_IDENTIFIER) ||
        !parser_expect(p, TOKEN_LPAREN))
        goto fail;
    AstNode *last = NULL;
    // Ak zoznam nie je prazdny, postupne citame jeho polozky.
    if (p->current.type != TOKEN_RPAREN)
    {
        while (p->error_code == PARSER_OK)
        {
            AstNode *param = parse_parameter(p);
            if (!param)
                goto fail;
            append(&func->as.function.params, &last, param);
            // Ak nie je ciarka, zoznam argumentov alebo parametrov sa skoncil.
            if (p->current.type != TOKEN_COMMA)
                break;
            parser_advance(p);
            if (p->current.type == TOKEN_RPAREN)
            {
                set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
        }
    }
    if (!parser_expect(p, TOKEN_RPAREN))
        goto fail;
    // Dvojbodka oznamuje explicitne zapisany datovy typ.
    if (p->current.type == TOKEN_COLON)
    {
        parser_advance(p);
        func->as.function.has_return_type = true;
        if (!parse_type(p, &func->as.function.return_type))
            goto fail;
    }
    // Za deklaraciou alebo hlavickou funkcie ocakavame znak rovna sa.
    if (!parser_expect(p, TOKEN_ASSIGN))
        goto fail;
    // Po hlavicke funkcie moze nasledovat samostatny odsadeny blok.
    if (p->current.type == TOKEN_NEWLINE)
    {
        parser_advance(p);
        func->as.function.body = parse_block(p);
    }
    else
    {
        func->as.function.body = parse_value(p);
        if (func->as.function.body && !end_of_statement(p))
            goto fail;
    }
    if (!func->as.function.body)
        goto fail;
    return func;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(func);
    return NULL;
}

/*
 * Overi povinny zaciatok suboru import ifj26.*.
 * Chybajuci alebo nespravny prolog je syntakticka chyba.
 */
static bool parse_prolog(Parser *p)
{
    if (!parser_expect(p, TOKEN_KW_IMPORT))
        return false;
    // Tu musi byt platny identifikator so spravnym textom.
    if (p->current.type != TOKEN_IDENTIFIER || !p->current.lexeme ||
        strcmp(p->current.lexeme, "ifj26") != 0)
    {
        set_error(p, PARSER_SYNTAX_ERROR);
        return false;
    }
    parser_advance(p);
    if (!parser_expect(p, TOKEN_DOT) || !parser_expect(p, TOKEN_MULTIPLY))
        return false;
    // Po hlavicke funkcie moze nasledovat samostatny odsadeny blok.
    if (p->current.type == TOKEN_NEWLINE)
    {
        skip_newlines(p);
        return p->error_code == PARSER_OK;
    }
    if (p->current.type == TOKEN_EOF)
        return true;
    set_error(p, PARSER_SYNTAX_ERROR);
    return false;
}

/*
 * Hlavny vstupny bod syntaktickej analyzy.
 * Po prologu spracuje zoznam funkcii a vrati koren AST programu.
 */
AstNode *parser_parse(Parser *p)
{
    if (!p)
        return NULL;
    if (!p->initialized)
    {
        set_error(p, PARSER_INTERNAL_ERROR);
        return NULL;
    }
    if (p->error_code != PARSER_OK)
        return NULL;

    // Najprv vytvorime hlavny AST uzol reprezentujuci cely program.
    AstNode *program = make_node(p, AST_PROGRAM);
    if (!program)
        return NULL;
    skip_newlines(p);
    // Ziadnu dalsiu cast programu nespracujeme bez platneho prologu.
    if (!parse_prolog(p))
        goto fail;
    AstNode *last = NULL;
    while (p->error_code == PARSER_OK && p->current.type != TOKEN_EOF)
    {
        bool main_flag = false;
        // Anotacia @main oznacuje vstupnu funkciu programu.
        if (p->current.type == TOKEN_AT)
        {
            unsigned int end_column = p->current.column + (unsigned int)p->current.length;
            unsigned int start_line = p->current.line;
            parser_advance(p);
            // Tu musi byt platny identifikator so spravnym textom.
            if (p->current.type != TOKEN_IDENTIFIER || !p->current.lexeme ||
                strcmp(p->current.lexeme, "main") != 0 ||
                p->current.line != start_line || p->current.column != end_column)
            {
                set_error(p, PARSER_SYNTAX_ERROR);
                goto fail;
            }
            main_flag = true;
            parser_advance(p);
            if (p->current.type == TOKEN_NEWLINE)
                skip_newlines(p);
        }
        // Kazdu najdenu funkciu pridame medzi funkcie programu.
        AstNode *func = parse_function(p, main_flag);
        if (!func)
            goto fail;
        append(&program->as.program.functions, &last, func);
        if (p->current.type == TOKEN_NEWLINE)
            skip_newlines(p);
        else if (p->current.type != TOKEN_EOF && p->current.type != TOKEN_KW_DEF &&
                 p->current.type != TOKEN_AT)
        {
            set_error(p, PARSER_SYNTAX_ERROR);
            goto fail;
        }
    }
    if (p->error_code != PARSER_OK)
        goto fail;
    // Po uspesnom spracovani vraciame zostaveny AST strom.
    return program;
// Pri chybe uvolnime rozpracovany AST, aby nevznikol unik pamate.
fail:
    ast_free(program);
    return NULL;
}

/*
 * Uvolni posledny token a odpoji lexer od parsera.
 * Vysledny AST sa uvolnuje samostatne cez ast_free.
 */
void parser_free(Parser *p)
{
    // Ak parser neexistuje, nemame s cim pracovat.
    if (!p)
        return;
    if (p->initialized)
        token_free(&p->current);
    p->initialized = false;
    p->lexer = NULL;
}