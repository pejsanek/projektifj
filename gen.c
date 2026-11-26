#include "gen.h"
#include <stdbool.h>
#include <stdarg.h>
#include <memory.h>
#include <stdlib.h>
#include "buffer.h"

typedef struct
{
    FILE *out;
    SymTable table;

    AstType func_ret;

    bool error;
} gen_state;

static gen_state current_state;

static void emit( const char *fmt, ...)
{
    va_list al;
    va_start(al, fmt);
    vfprintf(current_state.out, fmt, al);
    va_end(al);
    fputc(current_state.out, '\n');
}

static void gen_expr(const AstNode *n)
{

}

static void gen_expr_as(const AstNode *n, const AstType type)
{

}

static void gen_defvars(const AstNode *n)
{
    if (!n) return;

    switch (n->kind)
    {
        case AST_BLOCK:
            for (AstNode *s = n->as.block.statements; s ; s = s->next)
                gen_defvars(s);
            break;
        case AST_IF:
            gen_defvars(n->as.if_stmt.then_block);
            gen_defvars(n->as.if_stmt.else_block);
            break;
        case AST_WHILE:
            gen_defvars(n->as.while_stmt.body);
            break;
        case AST_VAR_DECL:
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
        case AST_EXPR_STMT: case AST_CALL: case AST_IDENTIFIER:
        case AST_LITERAL: case AST_UNARY: case AST_BINARY:
            return true;
        default:
            return false;
    }
}

static void gen_pop_params(const AstNode *p)
{
    if (!p)
        return;
    gen_pop_params(p->next);
    emit("POPS LF@%s$%u", p->as.parameter.name, p->as.parameter.id);
}

static void gen_body(AstNode *n)
{
    const AstNode *last  = n;
    if (n && (n->kind == AST_BLOCK))
    {
        for (last = n->as.block.statements ; last->next ; last = last->next)
            gen_statement();
    }
    //spracúvame všetky statementy vo funkcii okrem posledného, ten sa spracúva zvlášt pretože musí nechať návratovú hodnotu na zásobníku
    if (last && current_state.func_ret != AST_TYPE_UNIT && is_expression(last)) 
    {
        const AstNode *e = last->kind == AST_EXPR_STMT ? last->as.expr_stmt.expression : last;
        gen_expr_as(e, current_state.func_ret);
    } else 
    {
        if (last)
            gen_stmt(last);
        emit("PUSHS nil@nil");
    }   
}

static void gen_function(AstNode *fn)
{
    emit("");
    emit("# def %s", fn->as.function.name);
    emit("LABEL $f$%s", fn->as.function.name);
    emit("CREATEFRAME");
    emit("PUSHFRAME");

    for (AstNode *param = fn->as.function.params; param; param = param->next)
        emit("DEFVAR LF@%s$%u", param->as.parameter.name, param->as.parameter.id);
    
    gen_pop_params(fn->as.function.params);
    emit("POPFRAME");;
    emit("RETURN");
}

int generate(AstNode *program,  SymTable st, FILE *outs)
{
    if (!program || !outs) return 1;
    if (program->kind != AST_PROGRAM) return 2;

    gen_state state = { .out = outs, .table = st };

    const AstNode *main_fn = NULL;
    for (const AstNode *f = program->as.program.functions; f; f = f->next)
        if (f->as.function.is_main) 
            main_fn = f;
    if (!main_fn) 
        return 3;
    
    emit(".IFJcode26");
    emit("DEFVAR TRASH");
    emit("CALL $f%s", main_fn->as.function.name);

    for (const AstNode *f = program->as.program.functions; f && ! current_state.error; f = f->next)
        gen_function(f);
    
    if (current_state.error) return 4;

    return 0;
}