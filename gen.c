#include "gen.h"
#include <stdbool.h>
#include <stdarg.h>
#include <memory.h>
#include <stdlib.h>

#define T1 "GF@$t1"
#define T2 "GF@$t2"
#define T3 "GF@$t3"
#define TRASH "GF@$trash"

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

static bool is_numeric(AstType t) { return t == AST_TYPE_INT || t == AST_TYPE_DOUBLE; }

static void gen_binary(AstNode *expr)
{
    const AstNode *left = expr->as.binary.left;
    const AstNode *right = expr->as.binary.right;
    AstType left_t = left->inferred_type;
    AstType right_t = right->inferred_type;

    //spoločný typ, prevedie implicitnú konverziu int -> double, inak je typ určený podľa ľavého typu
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
            } else 
            {
                emit("ADDS");
            }
            break;
        case TOKEN_MINUS: emit("SUBS"); break;
        case TOKEN_MULTIPLY: emit("MULS"); break;
        case TOKEN_DIVIDE: emit(left_t == AST_TYPE_INT ? "IDIVS" : "DIVS"); break;
        
        case TOKEN_LESS:    emit("LTS"); break;
        case TOKEN_GREATER: emit("GTS"); break;
        case TOKEN_EQUAL:   emit("EQS"); break;

        case TOKEN_LESS_EQUAL:    emit("GTS"); emit("NOTS"); break;
        case TOKEN_GREATER_EQUAL: emit("LTS"); emit("NOTS"); break;
        case TOKEN_NOT_EQUAL:     emit("EQS"); emit("NOTS"); break;
        
        default:
            current_state.error = true;
            break;
    }
}

static void gen_expr(const AstNode *expr)
{
    if (!expr)
    {
        current_state.error = true;
        return;
    }

    switch (expr->kind)
    {
        case AST_LITERAL:
            gen_literal();
            break;
        case AST_UNARY:
            gen_expr(expr->as.unary.operand);
            emit(expr->inferred_type == AST_TYPE_DOUBLE ? "PUSHS float@-0x1p+0" : "PUSHS int@-1");
        case AST_BINARY:
            gen_binary(expr);
        case AST_IDENTIFIER:
            //gen_identifier();
            emit("# identifier");
        case AST_CALL:
            //gen_call();
            emit("# call");
        default:
            current_state.error = true;
            break;
    }
}

static void gen_expr_as(const AstNode *e, const AstType type)
{
    gen_expr(e);
    if (e && type == AST_TYPE_DOUBLE && e->inferred_type == AST_TYPE_INT)
        emit("INT2FLOATS");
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
    emit("DEFVAR ", TRASH);
    emit("DEFVAR ", T1);
    emit("DEFVAR ", T2);
    emit("DEFVAR ", T3);
    emit("CALL $f%s", main_fn->as.function.name);

    for (const AstNode *f = program->as.program.functions; f && ! current_state.error; f = f->next)
        gen_function(f);
    
    if (current_state.error) return 4;

    return 0;
}