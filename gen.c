#include "gen.h"
#include <stdbool.h>
#include <stdarg.h>
#include <memory.h>
#include <stdlib.h>
#include "buffer.h"

typedef struct
{
    Buffer *current;
    Buffer *current_vars;
    Buffer *out_buffer;

    unsigned next_var_id;
    const AstNode *func;

    bool error;
} gen_state;

static gen_state current_state;

#define BIND_CBUFFER(b) current_state.current = &b 
#define BIND_VBUFFER(b) current_state.current_vars = &b
#define UNBIND_CBUFFER() current_state.current = NULL
#define UNBIND_VBUFFER() current_state.current = NULL
#define APPEND_CBUFFER(b) buffer_append(current_state.current, b)

static void emit( const char *fmt, ...)
{
    va_list al;
    va_start(al, fmt);
    buffer_vprintf(current_state->current, fmt, al);
    va_end(al);
    buffer_write(current_state->current, '\n', 1);
}

static unsigned declare_var(char *name, AstType type)
{
    unsigned id = current_state->next_var_id++;
    emit("DEFVAR LF@%s$%u", name, id);
    return id;
}

static void gen_body(AstNode *n)
{
    if (n->kind == AST_BLOCK)
    {
        const AstNode *s = n->as.block.statements;
        for (; s ; s = s->next)
            gen_statement();
    } else
    {
        gen_statement();
    }
}

static void gen_function(AstNode *fn)
{
    current_state.func = fn;

    size_t p_count = 0;
    for (AstNode *p = fn->as.function.params; p ; p->next)
        p_count++;
    
    if (p_count > 0)
        const AstNode **params = malloc(p_count);

    Buffer vars = {0};
    Buffer fn_body = {0};

    BIND_CBUFFER(fn_body);
    BIND_VBUFFER(vars);

    if (np > 0) {
        const AstNode **ps = malloc(np * sizeof *ps);
        unsigned *ids = malloc(np * sizeof *ids);
        if (!ps || !ids) 
        {
            current_state.error = true;
            return;
        } else 
        {
            size_t i = 0;
            for (const AstNode *p = fn->as.function.params; p; p = p->next, i++) {
                ps[i] = p;
                ids[i] = declare_var(p->as.parameter.name, p->as.parameter.type);
            }
            for (size_t k = np; k-- > 0;)
                emit("POPS LF@%s$%u", ps[k]->as.parameter.name, ids[k]);
        }
        free(ps);
        free(ids);
    }

    //necha navratovu hodnotu na zasobniku
    AstType return_type = fn->as.function.return_type;
    gen_body(fn->as.function.body, true, return_type);
 
    if (return_type == AST_TYPE_UNIT) 
    {
        emit("POPS " TRASH);
        emit("PUSHS nil@nil");
    }
    emit("POPFRAME");
    emit("RETURN");

    BIND_CBUFFER(current_state.out_buffer);
    emit("");
    emit("# def %s", fn->as.function.name);
    emit("LABEL $f%s", fn->as.function.name);
    emit("CREATEFRAME");

    APPEND_CBUFFER(&vars);
    APPEND_CBUFFER(&fn_body);

    UNBIND_VBUFFER();

    buffer_free(fn_body);
    buffer_free(vars);
    current_state.func = NULL;
}

int generate(AstNode *program, FILE *outs)
{
    if (!program || !outs) return 1;
    if (program.kind != AST_PROGRAM) return 2;

    gen_state state = {0};

    BIND_CBUFFER(current_state.out_buffer);

    const AstNode *main_fn = NULL;
    for (const AstNode *f = program->as.program.functions; f; f = f->next)
        if (f->as.function.is_main) 
            main_fn = f;
    if (!main_fn) 
        return 3;
    
    emit(".IFJcode26");
    emit("DEFVAR TRASH");
    emit("CALL $f%s", main_fn->as.function.name);

    for (const AstNode *f = program->as.program.functions; f; f = f->next)
        gen_function(f);
    
    buffer_free(current_state.out_buffer);

    if (current_state.error) return 4;

    return 0;
}