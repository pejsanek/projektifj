/* Projekt IFJ 2026
 *  Alexander Vanoch (xvanoca00)
 *
 *  Generátor finálneho kódu, prechádza AST a SymTable a z toho postupne na výstup generuje výstupný kód IFJcode26
 */

#include "gen.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define T1 "GF@$t1" // pomocne premenne
#define T2 "GF@$t2"
#define T3 "GF@$t3"
#define TRASH "GF@$trash" // premenna na mazanie poloziek zo zasobniku

typedef struct
{
    FILE *out;
    SymTable table;

    AstType func_ret;
    unsigned next_label; // id pre generovane navestia aby neboli konflikty

    bool substr; // je potrebne funkciu substr
    bool error;  // nastala chyba niekde?
} gen_state;

static gen_state current_state;

static unsigned new_label()
{
    return ++(current_state.next_label);
}

// tieto deklaracie umoznuju funkciam sa volat navzajom
static void gen_expr_as(const AstNode *as, const AstType type);
static void gen_stmt(const AstNode *as);

static void emit(const char *fmt, ...)
{
    va_list al;
    va_start(al, fmt);
    vfprintf(current_state.out, fmt, al);
    va_end(al);
    fputc('\n', current_state.out);
}

// vstavaná funkcia ord
static void gen_ord()
{
    unsigned l = new_label();
    emit("POPS " T2); // index
    emit("POPS " T1); // retazec
    emit("LT " T3 " " T2 " int@0");
    emit("JUMPIFEQ $ord$%u$bad " T3 " bool@true", l);
    emit("STRLEN " T3 " " T1);
    emit("LT " T3 " " T2 " " T3);
    emit("JUMPIFEQ $ord$%u$bad " T3 " bool@false", l);
    emit("STRI2INT " T1 " " T1 " " T2);
    emit("PUSHS " T1);
    emit("JUMP $ord$%u$end", l);
    emit("LABEL $ord$%u$bad", l);
    emit("PUSHS int@-1");
    emit("LABEL $ord$%u$end", l);
}

// READ s nahradnou hodnotou pri chybe/EOF (READ vtedy vracia nil)
static void gen_read(const char *type, const char *fallback)
{
    unsigned l = new_label();
    emit("READ " T1 " %s", type);
    emit("JUMPIFNEQ $read$%u " T1 " nil@nil", l);
    emit("MOVE " T1 " %s", fallback);
    emit("LABEL $read$%u", l);
    emit("PUSHS " T1);
}

static void gen_substr_function()
{
    static const char *const code[] = {
        "",
        "# vstavana funkcia subStr(s, start, end)",
        "LABEL $builtin$subStr",
        "CREATEFRAME",
        "PUSHFRAME",
        "DEFVAR LF@s",
        "DEFVAR LF@start",
        "DEFVAR LF@end",
        "DEFVAR LF@len",
        "DEFVAR LF@cond",
        "DEFVAR LF@res",
        "DEFVAR LF@ch",
        "POPS LF@end", // posledny argument je na vrchu
        "POPS LF@start",
        "POPS LF@s",
        "STRLEN LF@len LF@s",
        "LT LF@cond LF@start int@0", // start < 0
        "JUMPIFEQ $builtin$subStr$err LF@cond bool@true",
        "LT LF@cond LF@end int@0", // end < 0
        "JUMPIFEQ $builtin$subStr$err LF@cond bool@true",
        "GT LF@cond LF@start LF@end", // start > end
        "JUMPIFEQ $builtin$subStr$err LF@cond bool@true",
        "LT LF@cond LF@start LF@len", // start >= strLength
        "JUMPIFEQ $builtin$subStr$err LF@cond bool@false",
        "GT LF@cond LF@end LF@len", // end > strLength
        "JUMPIFEQ $builtin$subStr$err LF@cond bool@true",
        "MOVE LF@res string@",
        "LABEL $builtin$subStr$loop",
        "JUMPIFEQ $builtin$subStr$done LF@start LF@end",
        "GETCHAR LF@ch LF@s LF@start",
        "CONCAT LF@res LF@res LF@ch",
        "ADD LF@start LF@start int@1",
        "JUMP $builtin$subStr$loop",
        "LABEL $builtin$subStr$done",
        "PUSHS LF@res",
        "POPFRAME",
        "RETURN",
        "LABEL $builtin$subStr$err",
        "EXIT int@40",
    };
    for (size_t i = 0; i < sizeof code / sizeof code[0]; i++)
        emit("%s", code[i]);
}

static void gen_builtin(const char *name, const AstNode *arg) // generuje vstavanu funkciu podla nazvu
{
    // typ prveho argumentu (pre print a toStr s parametrom Any)
    AstType at = arg ? arg->inferred_type : AST_TYPE_UNKNOWN;

    if (strcmp(name, "print") == 0)
    {
        emit("POPS " T1);
        emit(at == AST_TYPE_UNIT ? "WRITE string@()" : "WRITE " T1);
        emit("PUSHS nil@nil");
    }
    else if (strcmp(name, "readLine") == 0)
    {
        gen_read("string", "string@");
    }
    else if (strcmp(name, "readInt") == 0)
    {
        gen_read("int", "int@0");
    }
    else if (strcmp(name, "readDouble") == 0)
    {
        gen_read("float", "float@0x0p+0");
    }
    else if (strcmp(name, "toStr") == 0)
    {
        if (at == AST_TYPE_INT)
        {
            emit("INT2STRS");
        }
        else if (at == AST_TYPE_DOUBLE)
        {
            emit("FLOAT2STRS"); // %.2f
        }
        else if (at == AST_TYPE_UNIT)
        {
            emit("POPS " TRASH);
            emit("PUSHS string@()");
        } // String ostane, ako je
    }
    else if (strcmp(name, "toInt") == 0)
    {
        emit("FLOAT2INTS");
    }
    else if (strcmp(name, "strLength") == 0)
    {
        emit("POPS " T1);
        emit("STRLEN " T1 " " T1);
        emit("PUSHS " T1);
    }
    else if (strcmp(name, "ord") == 0)
    {
        gen_ord();
    }
    else if (strcmp(name, "chr") == 0)
    {
        emit("INT2CHARS");
    }
    else if (strcmp(name, "subStr") == 0)
    {
        current_state.substr = true;
        emit("CALL $builtin$subStr");
    }
    else
    {
        current_state.error = true;
    }
}

static bool is_numeric(AstType t)
{
    return t == AST_TYPE_INT || t == AST_TYPE_DOUBLE;
}

static void gen_binary(const AstNode *expr) // generuje operator s dvoma operandami
{
    const AstNode *left = expr->as.binary.left;
    const AstNode *right = expr->as.binary.right;
    AstType left_t = left->inferred_type;
    AstType right_t = right->inferred_type;

    // spoločný typ, prevedie implicitnú konverziu int -> double, inak je typ určený podľa ľavého typu
    AstType ot = (is_numeric(left_t) && is_numeric(right_t) && left_t != right_t) ? AST_TYPE_DOUBLE : left_t;
    gen_expr_as(left, ot);
    gen_expr_as(right, ot);

    switch (expr->as.binary.op)
    {
    case TOKEN_PLUS:
        if (ot == AST_TYPE_STRING)
        {
            emit("POPS " T2);
            emit("POPS " T1);
            emit("CONCAT " T1 " " T1 " " T2);
            emit("PUSHS " T1);
        }
        else
        {
            emit("ADDS");
        }
        break;
    case TOKEN_MINUS:
        emit("SUBS");
        break;
    case TOKEN_MULTIPLY:
        emit("MULS");
        break;
    case TOKEN_DIVIDE:
        emit(ot == AST_TYPE_INT ? "IDIVS" : "DIVS");
        break;

    case TOKEN_LESS:
        emit("LTS");
        break;
    case TOKEN_GREATER:
        emit("GTS");
        break;
    case TOKEN_EQUAL:
        emit("EQS");
        break;

    case TOKEN_LESS_EQUAL:
        emit("GTS");
        emit("NOTS");
        break;
    case TOKEN_GREATER_EQUAL:
        emit("LTS");
        emit("NOTS");
        break;
    case TOKEN_NOT_EQUAL:
        emit("EQS");
        emit("NOTS");
        break;

    default:
        current_state.error = true;
        break;
    }
}

static void put_string_char(FILE *f, unsigned char c)
{
    if (c <= 32 || c == '#' || c == '\\')
        fprintf(f, "\\%03u", (unsigned)c);
    else
        fputc(c, f);
}

static void put_string_literal(FILE *f, const char *text)
{
    fputs("string@", f);
    for (const char *p = text; *p; p++)
        put_string_char(f, (unsigned char)*p);
}

static void put_int_literal(FILE *f, const char *text)
{
    fputs("int@", f);
    for (const char *p = text; *p; p++)
        if (*p != '_')
            fputc(*p, f);
}

static void put_double_literal(const char *text)
{
    size_t n = strlen(text);
    char *tmp = malloc(n + 1);
    if (!tmp)
    {
        current_state.error = true;
        return;
    }
    size_t k = 0;
    for (size_t i = 0; i < n; i++)
        if (text[i] != '_' && text[i] != 'd' && text[i] != 'D')
            tmp[k++] = text[i];
    tmp[k] = '\0';
    fprintf(current_state.out, "float@%a", strtod(tmp, NULL));
    free(tmp);
}

static void gen_literal(const AstNode *lit) // generuje literály - číslo, reťazec,iné
{
    const char *text = lit->as.literal.text ? lit->as.literal.text : "";

    fputs("PUSHS ", current_state.out);
    switch (lit->as.literal.token_type)
    {
    case TOKEN_INT_LITERAL:
        put_int_literal(current_state.out, text);
        break;
    case TOKEN_DOUBLE_LITERAL:
        put_double_literal(text);
        break;
    case TOKEN_STRING_LITERAL:
        put_string_literal(current_state.out, text);
        break;
    case TOKEN_MULTILINE_STRING_LITERAL:
        put_string_literal(current_state.out, text);
        break;
    case TOKEN_LPAREN:
    case TOKEN_RPAREN:
    case TOKEN_KW_UNIT:
        fputs("nil@nil", current_state.out);
        break;
    default:
        current_state.error = true;
        break;
    }
    fputc('\n', current_state.out);
}

typedef struct
{
    const char *name;
    unsigned id; // id sluzi proti konfilktu nazvom
} Var;

static Var var_of(const AstNode *decl) // meno, id premenej
{
    if (decl && decl->kind == AST_VAR_DECL)
        return (Var){decl->as.var_decl.name, decl->as.var_decl.id};
    if (decl && decl->kind == AST_PARAMETER)
        return (Var){decl->as.parameter.name, decl->as.parameter.id};

    current_state.error = true;
    return (Var){"$invalid", 0};
}

static void gen_call(const AstNode *call) // Generuje volanie funkcie
{
    const char *name = call->as.call.name;
    const SymTableItem *fn = symtable_search(current_state.table, name);
    if (!fn || !fn->is_function)
    {
        current_state.error = true;
        return;
    }

    // argumenty zlava doprava, s konverziou na typ parametra (Any = AST_TYPE_UNKNOWN sa neprevadza).
    size_t i = 0;
    for (const AstNode *a = call->as.call.args; a; a = a->next, i++)
        gen_expr_as(a, i < fn->param_count ? fn->param_types[i] : AST_TYPE_UNKNOWN);

    if (fn->is_builtin)
        gen_builtin(name, call->as.call.args);
    else
        emit("CALL $f$%s", name);
}

static void gen_expr(const AstNode *expr) // Generovanie výrazov
{
    if (!expr)
    {
        current_state.error = true;
        return;
    }

    switch (expr->kind)
    {
    case AST_LITERAL:
        gen_literal(expr);
        break;
    case AST_UNARY: // záporné čísla
        gen_expr(expr->as.unary.operand);
        emit(expr->inferred_type == AST_TYPE_DOUBLE ? "PUSHS float@-0x1p+0" : "PUSHS int@-1");
        emit("MULS");
        break;
    case AST_BINARY:
        gen_binary(expr);
        break;
    case AST_IDENTIFIER: {
        Var v = var_of(expr->as.identifier.decl);
        emit("PUSHS LF@%s$%u", v.name, v.id);
        break;
    }
    case AST_CALL:
        gen_call(expr);
        break;
    default:
        current_state.error = true;
        break;
    }
}

static void gen_expr_as(const AstNode *e, const AstType type) // implicitna konverzia int to float
{
    gen_expr(e);
    if (e && type == AST_TYPE_DOUBLE && e->inferred_type == AST_TYPE_INT)
        emit("INT2FLOATS");
}

static void gen_defvars(const AstNode *n) // premenne pre podbloky
{
    if (!n)
        return;

    switch (n->kind) // rekurziou prechadzame podbloky dokym sa nedostaneme k samotnym deklaraciam
    {
    case AST_BLOCK:
        for (AstNode *s = n->as.block.statements; s; s = s->next)
            gen_defvars(s);
        break;
    case AST_IF:
        gen_defvars(n->as.if_stmt.then_block);
        gen_defvars(n->as.if_stmt.else_block);
        break;
    case AST_WHILE:
        gen_defvars(n->as.while_stmt.body);
        break;
    case AST_VAR_DECL: // samotna deklaracia premennych
        emit("DEFVAR LF@%s$%u", n->as.var_decl.name, n->as.var_decl.id);
        break;
    default:
        break;
    }
}

static bool is_expression(const AstNode *n)
{
    switch (n->kind)
    {
    case AST_EXPR_STMT:
    case AST_CALL:
    case AST_IDENTIFIER:
    case AST_LITERAL:
    case AST_UNARY:
    case AST_BINARY:
        return true;
    default:
        return false;
    }
}

static void gen_pop_params(const AstNode *p) // vybera predane argumenty zo zasobniku do lokalnych premennych
{
    if (!p)
        return;
    gen_pop_params(p->next);
    emit("POPS LF@%s$%u", p->as.parameter.name, p->as.parameter.id);
}

static void gen_body(const AstNode *n) // telo vetyy if, while, atd..
{
    if (n && n->kind == AST_BLOCK)
    {
        for (const AstNode *s = n->as.block.statements; s; s = s->next)
            gen_stmt(s);
    }
    else if (n)
    {
        gen_stmt(n);
    }
}

static void gen_stmt(const AstNode *s) // generuje príkaz
{
    switch (s->kind)
    {
    case AST_VAR_DECL: {
        Var v = var_of(s);
        gen_expr_as(s->as.var_decl.initializer, s->inferred_type);
        emit("POPS LF@%s$%u", v.name, v.id);
        break;
    }

    case AST_ASSIGN: {
        Var v = var_of(s->as.assign.decl);
        gen_expr_as(s->as.assign.value, s->inferred_type);
        emit("POPS LF@%s$%u", v.name, v.id);
        break;
    }

    case AST_IF: {
        unsigned l = new_label();
        gen_expr(s->as.if_stmt.condition);
        emit("PUSHS bool@false");
        emit("JUMPIFEQS $if$%u$else", l);
        gen_body(s->as.if_stmt.then_block);
        emit("JUMP $if$%u$end", l);
        emit("LABEL $if$%u$else", l);
        gen_body(s->as.if_stmt.else_block);
        emit("LABEL $if$%u$end", l);
        break;
    }

    case AST_WHILE: {
        unsigned l = new_label();
        emit("LABEL $while$%u$start", l);
        gen_expr(s->as.while_stmt.condition);
        emit("PUSHS bool@false");
        emit("JUMPIFEQS $while$%u$end", l);
        gen_body(s->as.while_stmt.body);
        emit("JUMP $while$%u$start", l);
        emit("LABEL $while$%u$end", l);
        break;
    }

    case AST_RETURN: {
        const AstNode *v = s->as.return_stmt.value;
        if (current_state.func_ret == AST_TYPE_UNIT)
        {
            // hodnota sa vyhodnoti, ale funkcia typu Unit vrati ()
            if (v)
            {
                gen_expr(v);
                emit("POPS " TRASH);
            }
            emit("PUSHS nil@nil");
        }
        else
        {
            gen_expr_as(v, current_state.func_ret);
        }
        emit("POPFRAME");
        emit("RETURN");
        break;
    }

    case AST_EXPR_STMT:
        if (s->as.expr_stmt.expression)
        {
            gen_expr(s->as.expr_stmt.expression);
            emit("POPS " TRASH);
        }
        break;

    case AST_BLOCK:
        gen_body(s);
        break;

    default: // vyraz/volanie priamo ako prikaz
        gen_expr(s);
        emit("POPS " TRASH);
        break;
    }
}

static void gen_fn_body(const AstNode *n) // prechadza telo funkcie a vytvara po jednom prikazy
{
    const AstNode *last = n;
    if (n && (n->kind == AST_BLOCK))
    {
        for (last = n->as.block.statements; last && last->next; last = last->next)
            gen_stmt(last);
    }
    // spracúvame všetky statementy vo funkcii okrem posledného, ten sa spracúva zvlášt pretože musí nechať návratovú
    // hodnotu na zásobníku
    if (last && current_state.func_ret != AST_TYPE_UNIT && is_expression(last))
    {
        const AstNode *e = last->kind == AST_EXPR_STMT ? last->as.expr_stmt.expression : last;
        gen_expr_as(e, current_state.func_ret);
    }
    else
    {
        if (last)
            gen_stmt(last);
        emit("PUSHS nil@nil");
    }
}

static void gen_function(const AstNode *fn)
{
    emit("");
    emit("# def %s", fn->as.function.name);
    emit("LABEL $f$%s", fn->as.function.name);
    emit("CREATEFRAME");
    emit("PUSHFRAME");

    current_state.func_ret = fn->inferred_type;

    for (AstNode *param = fn->as.function.params; param; param = param->next)
        emit("DEFVAR LF@%s$%u", param->as.parameter.name, param->as.parameter.id);

    gen_defvars(fn->as.function.body);
    gen_pop_params(fn->as.function.params);
    gen_fn_body(fn->as.function.body);

    emit("POPFRAME");
    ;
    emit("RETURN");
}

int generate(AstNode *program, SymTable st, FILE *outs) // hlavná funkcia generátoru, jediná ktorá je dostupná z vonku
{
    if (!program || !outs)
        return 99;
    if (program->kind != AST_PROGRAM)
        return 99;

    current_state.table = st;
    current_state.out = outs;

    const AstNode *main_fn = NULL;
    for (const AstNode *f = program->as.program.functions; f; f = f->next)
        if (f->as.function.is_main)
            main_fn = f;
    if (!main_fn)
        return 99;

    emit(".IFJcode26");    // hlavicka
    emit("DEFVAR " TRASH); // pomocna premena pre nepotrebne hodnoty
    emit("DEFVAR " T1);    // pomocne premene pre rozne veci
    emit("DEFVAR " T2);
    emit("DEFVAR " T3);
    emit("CALL $f$%s", main_fn->as.function.name);
    emit("POPS " TRASH);
    emit("EXIT int@0");

    for (const AstNode *f = program->as.program.functions; f && !current_state.error; f = f->next)
        gen_function(f);

    if (current_state.substr) // ked sa vyskytne substr v programe, prida sa funkcia do programu
        gen_substr_function();

    if (fflush(outs) != 0 || ferror(outs))
        current_state.error = true;

    return current_state.error ? 99 : 0;
}