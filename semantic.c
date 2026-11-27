/* Projekt IFJ 2026
 *  Pavol Kováčik (xkovacp00)
 *
 *  Kontroluje semanticku spravnost programu, datove typy, rozsahy platnosti identifikatorov a volania funkcii.
 */

#include "semantic.h"
#include <stdlib.h>
#include <string.h>

// informacie o bloku
typedef struct
{
    AstType result;      // typ vysledku (posledny prikaz bloku)
    bool always_returns; // vsetky cesty konci prikazom return
} BlockInfo;

static SemanticResult analyze_expr(SemanticContext *cntxt, AstNode *expr, AstType *out_type);
static SemanticResult analyze_stmt_list(SemanticContext *cntxt, AstNode *stmts, BlockInfo *info);
static SemanticResult analyze_single(SemanticContext *cntxt, AstNode *curr, BlockInfo *info);
static SemanticResult analyze_function(SemanticContext *cntxt, AstNode *fn);

static SemanticResult scope_push(SemanticContext *cntxt)
{
    if (!cntxt)
    {
        return ERR_INTERNAL;
    }

    ScopeNode *new_scope = malloc(sizeof(ScopeNode));
    if (!new_scope)
    {
        return ERR_INTERNAL;
    }

    new_scope->table = symtable_init();
    new_scope->parent = cntxt->current_scope;
    cntxt->current_scope = new_scope; // push do zasobnika

    return SEM_OK;
}

static SemanticResult scope_pop(SemanticContext *cntxt)
{
    if (!cntxt || !cntxt->current_scope)
    {
        return SEM_OK;
    }

    ScopeNode *parent = cntxt->current_scope->parent;

    symtable_free(cntxt->current_scope->table); // uvolnenie tabulky bloku
    free(cntxt->current_scope);                 // uvolnenie bloku

    cntxt->current_scope = parent; // pop zo zasobnika

    return SEM_OK;
}

static SymTableItem *scope_lookup(SemanticContext *cntxt, const char *key)
{
    if (!cntxt || !key)
    {
        return NULL;
    }

    ScopeNode *curr = cntxt->current_scope;
    while (curr != NULL)
    {
        // hladanie v tabulke aktualneho scopu
        SymTableItem *found = symtable_search(curr->table, key);
        if (found)
        {
            // najdena zhoda vo vnorenom scope
            return found;
        }
        // posun na dalsi scope
        curr = curr->parent;
    }

    // hladanie v globalnej tabulke
    return symtable_search(cntxt->global_table, key);
}

// pomocne typove fn
//  true ak je typ Int alebo Double
static bool is_numeric(AstType t)
{
    return t == AST_TYPE_INT || t == AST_TYPE_DOUBLE;
}

// typ kt mozeme ulozit/predat/vratit
static bool is_value_type(AstType t)
{
    return is_numeric(t) || t == AST_TYPE_STRING || t == AST_TYPE_UNIT;
}

// ci je hodnota typu src priradna do typu target
static bool assignable(AstType target, AstType src)
{
    return target == src || (target == AST_TYPE_DOUBLE && src == AST_TYPE_INT);
}

// vstavane fn

typedef struct
{
    const char *name;
    AstType ret;
    size_t argc;
    AstType params[3];
} BuiltinDef;

// AST_TYPE_UNKNOWN v parametroch znamena zastupny typ Any
#define ANY AST_TYPE_UNKNOWN
static const BuiltinDef BUILTINS[] = {
    {"print", AST_TYPE_UNIT, 1, {ANY, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"readLine", AST_TYPE_STRING, 0, {AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"readInt", AST_TYPE_INT, 0, {AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"readDouble", AST_TYPE_DOUBLE, 0, {AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"toStr", AST_TYPE_STRING, 1, {ANY, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"toInt", AST_TYPE_INT, 1, {AST_TYPE_DOUBLE, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"strLength", AST_TYPE_INT, 1, {AST_TYPE_STRING, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
    {"subStr", AST_TYPE_STRING, 3, {AST_TYPE_STRING, AST_TYPE_INT, AST_TYPE_INT}},
    {"ord", AST_TYPE_INT, 2, {AST_TYPE_STRING, AST_TYPE_INT, AST_TYPE_UNKNOWN}},
    {"chr", AST_TYPE_STRING, 1, {AST_TYPE_INT, AST_TYPE_UNKNOWN, AST_TYPE_UNKNOWN}},
};
#undef ANY

// registracia vstavanych funkcii do globalnej tabulky
static SemanticResult register_builtins(SemanticContext *cntxt)
{
    size_t n = sizeof(BUILTINS) / sizeof(BUILTINS[0]);
    for (size_t i = 0; i < n; i++)
    {
        const BuiltinDef *b = &BUILTINS[i];
        AstType *pt = NULL;
        if (b->argc > 0)
        {
            pt = malloc(b->argc * sizeof(AstType)); // uvolni ho symtable_free
            if (!pt)
            {
                return ERR_INTERNAL;
            }
            memcpy(pt, b->params, b->argc * sizeof(AstType));
        }

        SymTableItem item = {
            .key = (char *)b->name,
            .data_type = b->ret,
            .is_function = true,
            .is_builtin = true,
            .has_explicit_type = true,
            .param_count = b->argc,
            .param_types = pt,
            .decl = NULL,
            .state = 2, // vstavana netreba analyzovat
        };

        if (!symtable_insert(&cntxt->global_table, item))
        {
            free(pt);
            return ERR_INTERNAL;
        }
    }
    return SEM_OK;
}

SemanticResult semantic_init(SemanticContext *cntxt)
{
    if (!cntxt)
    {
        return ERR_INTERNAL;
    }

    // inicializacia
    cntxt->global_table = symtable_init();
    cntxt->current_scope = NULL;
    cntxt->has_explicit_ret = false;
    cntxt->has_return_stmt = false;
    cntxt->has_main = false;
    cntxt->current_func_ret = AST_TYPE_UNKNOWN;
    cntxt->var_counter = 0;

    return register_builtins(cntxt);
}

void semantic_free(SemanticContext *cntxt)
{
    if (!cntxt)
    {
        return;
    }

    // popovanie zasobnika scopov
    while (cntxt->current_scope)
    {
        scope_pop(cntxt);
    }

    // uvolnenie globalnej tabulky
    symtable_free(cntxt->global_table);
    cntxt->global_table = NULL;
}

static SemanticResult register_functions(SemanticContext *cntxt, AstNode *root)
{
    if (!cntxt || !root || root->kind != AST_PROGRAM)
    {
        return ERR_INTERNAL;
    }
    unsigned int main_count = 0;

    for (AstNode *fn = root->as.program.functions; fn; fn = fn->next)
    {
        if (fn->kind != AST_FUNCTION || !fn->as.function.name)
        {
            return ERR_INTERNAL;
        }

        if (symtable_search(cntxt->global_table, fn->as.function.name))
        {
            return ERR_SEM_REDEF;
        }
        size_t param_count = 0;
        for (AstNode *p = fn->as.function.params; p != NULL; p = p->next)
        {
            param_count++;
        }

        AstType *param_types = NULL;
        if (param_count > 0)
        {
            param_types = malloc(param_count * sizeof(AstType));
            if (!param_types)
            {
                return ERR_INTERNAL;
            }

            size_t idx = 0;
            for (AstNode *p = fn->as.function.params; p != NULL; p = p->next)
            {
                param_types[idx++] = p->as.parameter.type;
            }
        }

        SymTableItem item = {.key = fn->as.function.name,
                             .data_type =
                                 fn->as.function.has_return_type ? fn->as.function.return_type : AST_TYPE_UNKNOWN,
                             .is_function = true,
                             .is_mutable = false,
                             .is_main = fn->as.function.is_main,
                             .has_explicit_type = fn->as.function.has_return_type,
                             .param_count = param_count,
                             .param_types = param_types,
                             .decl = fn,
                             .state = 0};

        if (!symtable_insert(&cntxt->global_table, item))
        {
            free(param_types);
            return ERR_INTERNAL;
        }

        if (fn->as.function.is_main)
        {
            main_count++;
            if (main_count > 1)
            {
                return ERR_SEM_REDEF;
            }
            if (fn->as.function.params != NULL)
            {
                return ERR_SEM_PARAMS;
            }
            if (!fn->as.function.has_return_type || fn->as.function.return_type != AST_TYPE_UNIT)
            {
                return ERR_SEM_TYPE;
            }
        }
    }
    if (main_count == 0)
    {
        return ERR_SEM_UNDEF;
    }
    cntxt->has_main = true;
    return SEM_OK;
}

// true ak ide o relacny alebo porovnavaci operator
static bool is_comparison_op(TokenType op)
{
    return op == TOKEN_EQUAL || op == TOKEN_NOT_EQUAL || op == TOKEN_LESS || op == TOKEN_LESS_EQUAL ||
           op == TOKEN_GREATER || op == TOKEN_GREATER_EQUAL;
}

static SemanticResult analyze_expr(SemanticContext *cntxt, AstNode *expr, AstType *out_type)
{
    if (!cntxt || !expr || !out_type)
    {
        return ERR_INTERNAL;
    }

    // prednastavyme ako neznamy typ
    *out_type = AST_TYPE_UNKNOWN;
    expr->inferred_type = AST_TYPE_UNKNOWN;

    switch (expr->kind)
    {
    case AST_LITERAL: {
        // urci typ podla tokenu
        switch (expr->as.literal.token_type)
        {
        case TOKEN_INT_LITERAL:
            *out_type = AST_TYPE_INT;
            break;
        case TOKEN_DOUBLE_LITERAL:
            *out_type = AST_TYPE_DOUBLE;
            break;
        case TOKEN_STRING_LITERAL:
        case TOKEN_MULTILINE_STRING_LITERAL:
            *out_type = AST_TYPE_STRING;
            break;
        case TOKEN_LPAREN:
        case TOKEN_RPAREN:
        case TOKEN_KW_UNIT:
            *out_type = AST_TYPE_UNIT;
            break;
        default:
            return ERR_SEM_TYPE;
        }
        expr->inferred_type = *out_type;
        return SEM_OK;
    }

    case AST_IDENTIFIER: {
        const char *name = expr->as.identifier.name;
        if (!name)
        {
            return ERR_INTERNAL;
        }

        // hlada premennu alebo param
        SymTableItem *sym = scope_lookup(cntxt, name);
        if (sym == NULL || sym->is_function)
        {
            return ERR_SEM_UNDEF;
        }
        expr->as.identifier.decl = sym->decl;

        *out_type = (AstType)sym->data_type;
        expr->inferred_type = *out_type;
        return SEM_OK;
    }

    case AST_UNARY: {
        // unarny minus nad cislami
        if (expr->as.unary.op != TOKEN_MINUS)
        {
            return ERR_SEM_TYPE;
        }

        AstType operand_type = AST_TYPE_UNKNOWN;
        SemanticResult res = analyze_expr(cntxt, expr->as.unary.operand, &operand_type);
        if (res != SEM_OK)
        {
            return res;
        }

        if (operand_type != AST_TYPE_INT && operand_type != AST_TYPE_DOUBLE)
        {
            return ERR_SEM_TYPE;
        }

        *out_type = operand_type;
        expr->inferred_type = *out_type;
        return SEM_OK;
    }

    case AST_BINARY: {
        AstType left_type = AST_TYPE_UNKNOWN;
        AstType right_type = AST_TYPE_UNKNOWN;

        SemanticResult res = analyze_expr(cntxt, expr->as.binary.left, &left_type);
        if (res != SEM_OK)
        {
            return res;
        }

        res = analyze_expr(cntxt, expr->as.binary.right, &right_type);
        if (res != SEM_OK)
        {
            return res;
        }

        TokenType op = expr->as.binary.op;

        bool both_num = is_numeric(left_type) && is_numeric(right_type);
        bool both_str = left_type == AST_TYPE_STRING && right_type == AST_TYPE_STRING;

        // porovnavacie operatory vracaju Boolean; Boolean/Unit operandy nie
        if (is_comparison_op(op))
        {
            if (!both_num && !both_str)
            {
                return ERR_SEM_TYPE;
            }
            *out_type = AST_TYPE_BOOLEAN;
            expr->inferred_type = *out_type;
            return SEM_OK;
        }

        // aritmeticke operatory (String len +)
        if (op == TOKEN_PLUS || op == TOKEN_MINUS || op == TOKEN_MULTIPLY || op == TOKEN_DIVIDE)
        {
            if (both_num)
            {
                *out_type =
                    (left_type == AST_TYPE_DOUBLE || right_type == AST_TYPE_DOUBLE) ? AST_TYPE_DOUBLE : AST_TYPE_INT;
            }
            else if (both_str && op == TOKEN_PLUS)
            {
                *out_type = AST_TYPE_STRING; // konkatenacia
            }
            else
            {
                return ERR_SEM_TYPE;
            }
            expr->inferred_type = *out_type;
            return SEM_OK;
        }

        return ERR_SEM_TYPE;
    }

    case AST_CALL: {
        const char *fn_name = expr->as.call.name;
        if (!fn_name)
        {
            return ERR_INTERNAL;
        }

        // fn su registrovane v globalnej tabulke symbolov
        SymTableItem *fn_sym = symtable_search(cntxt->global_table, fn_name);
        if (fn_sym == NULL || !fn_sym->is_function)
        {
            return ERR_SEM_UNDEF;
        }

        // overenie poctu argumentov
        size_t arg_count = 0;
        for (AstNode *arg = expr->as.call.args; arg != NULL; arg = arg->next)
        {
            arg_count++;
        }

        if (arg_count != fn_sym->param_count)
        {
            return ERR_SEM_PARAMS;
        }

        // kontrola typu kazdeho argumentu
        size_t idx = 0;
        for (AstNode *arg = expr->as.call.args; arg != NULL; arg = arg->next)
        {
            AstType arg_type = AST_TYPE_UNKNOWN;
            SemanticResult res = analyze_expr(cntxt, arg, &arg_type);
            if (res != SEM_OK)
            {
                return res;
            }

            AstType expected = fn_sym->param_types[idx];
            bool ok = (fn_sym->is_builtin && expected == AST_TYPE_UNKNOWN) ? is_value_type(arg_type)
                                                                           : assignable(expected, arg_type);
            if (!ok)
            {
                return ERR_SEM_PARAMS;
            }
            idx++;
        }
        // navratovy typ bez expl typu odvodime z funkcie
        if (!fn_sym->is_builtin && !fn_sym->has_explicit_type)
        {
            if (fn_sym->state == 1)
            {
                return ERR_SEM_TYPE; // rekurzia bez explicitneho typu
            }
            if (fn_sym->state == 0)
            {
                SemanticResult res = analyze_function(cntxt, fn_sym->decl);
                if (res != SEM_OK)
                {
                    return res;
                }
            }
        }

        if (fn_sym->data_type == AST_TYPE_UNKNOWN)
        {
            return ERR_SEM_TYPE;
        }

        *out_type = (AstType)fn_sym->data_type;
        expr->inferred_type = *out_type;
        return SEM_OK;
    }
    default:
        return ERR_SEM_OTHER;
    }
}

// telo vetvy if/while: blok alebo jeden prikaz (vlastny scope)
static SemanticResult analyze_branch(SemanticContext *cntxt, AstNode *node, BlockInfo *info)
{
    info->result = AST_TYPE_UNIT;
    info->always_returns = false;

    if (node == NULL)
    {
        return SEM_OK;
    }
    if (node->kind == AST_BLOCK)
    {
        return analyze_single(cntxt, node, info); // blok si vytvori scope sam
    }

    SemanticResult res = scope_push(cntxt);
    if (res != SEM_OK)
    {
        return res;
    }
    res = analyze_single(cntxt, node, info);
    scope_pop(cntxt);
    return res;
}

// analyza jedneho prikazu; vysledok do info
static SemanticResult analyze_single(SemanticContext *cntxt, AstNode *curr, BlockInfo *info)
{
    if (!cntxt || !curr || !info)
    {
        return ERR_INTERNAL;
    }

    SemanticResult res = SEM_OK;
    info->result = AST_TYPE_UNIT;
    info->always_returns = false;

    switch (curr->kind)
    {
    case AST_BLOCK: {
        res = scope_push(cntxt);
        if (res != SEM_OK)
        {
            return res;
        }

        if (curr->as.block.statements != NULL)
        {
            res = analyze_stmt_list(cntxt, curr->as.block.statements, info);
        }

        scope_pop(cntxt);
        return res;
    }

    case AST_VAR_DECL: {
        if (!cntxt->current_scope)
        {
            return ERR_INTERNAL;
        }

        const char *name = curr->as.var_decl.name;
        if (!name || curr->as.var_decl.initializer == NULL)
        {
            return ERR_INTERNAL;
        }

        // premenna/konstanta nesmie byt redefinovana v rovnakom scope
        if (symtable_search(cntxt->current_scope->table, name) != NULL)
        {
            return ERR_SEM_REDEF;
        }

        // inicializator sa analyzuje PRED vlozenim premennej
        AstType init_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.var_decl.initializer, &init_type);
        if (res != SEM_OK)
        {
            return res;
        }

        // Boolean/UNKNOWN sa nedaju ulozit
        if (!is_value_type(init_type))
        {
            return ERR_SEM_TYPE;
        }

        AstType final_type = init_type;
        if (curr->as.var_decl.has_type)
        {
            final_type = curr->as.var_decl.declared_type;
            if (!is_value_type(final_type) || !assignable(final_type, init_type))
            {
                return ERR_SEM_TYPE;
            }
        }

        curr->as.var_decl.id = ++cntxt->var_counter;

        SymTableItem item = {.key = (char *)name,
                             .data_type = final_type,
                             .is_function = false,
                             .is_mutable = curr->as.var_decl.is_mutable, // true - var, false - val
                             .is_main = false,
                             .has_explicit_type = curr->as.var_decl.has_type,
                             .param_count = 0,
                             .param_types = NULL,
                             .decl = curr};

        if (!symtable_insert(&cntxt->current_scope->table, item))
        {
            return ERR_INTERNAL;
        }
        curr->inferred_type = final_type;
        return SEM_OK; // vysledok bloku zakonceneho definiciou je Unit
    }

    case AST_ASSIGN: {
        const char *name = curr->as.assign.name;
        if (!name)
        {
            return ERR_INTERNAL;
        }

        SymTableItem *sym = scope_lookup(cntxt, name);
        if (sym == NULL || sym->is_function)
        {
            return ERR_SEM_UNDEF;
        }
        curr->as.assign.decl = sym->decl;

        if (!sym->is_mutable)
        {
            return ERR_SEM_MUT;
        }

        AstType rhs_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.assign.value, &rhs_type);
        if (res != SEM_OK)
        {
            return res;
        }

        // Int->Double povolene, Boolean nie
        if (!is_value_type(rhs_type) || !assignable(sym->data_type, rhs_type))
        {
            return ERR_SEM_TYPE;
        }
        curr->inferred_type = sym->data_type;
        return SEM_OK;
    }

    case AST_RETURN: {
        cntxt->has_return_stmt = true;

        // return vyzaduje explicitny navratovy typ funkcie
        if (!cntxt->has_explicit_ret)
        {
            return ERR_SEM_TYPE;
        }

        if (curr->as.return_stmt.value != NULL)
        {
            AstType ret_type = AST_TYPE_UNKNOWN;
            res = analyze_expr(cntxt, curr->as.return_stmt.value, &ret_type);
            if (res != SEM_OK)
            {
                return res;
            }

            if (!is_value_type(ret_type))
            {
                return ERR_SEM_TYPE;
            }
            // pri explicitnom Unit sa hodnota zahodi inak musi byt kompatibilna
            if (cntxt->current_func_ret != AST_TYPE_UNIT && !assignable(cntxt->current_func_ret, ret_type))
            {
                return ERR_SEM_TYPE;
            }
        }
        else if (cntxt->current_func_ret != AST_TYPE_UNIT)
        {
            return ERR_SEM_OTHER; // samostatny return len v Unit funkcii
        }

        info->always_returns = true;
        return SEM_OK;
    }

    case AST_IF: {
        AstType cond_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.if_stmt.condition, &cond_type);
        if (res != SEM_OK)
        {
            return res;
        }

        // podmienka v if musi mat typ boolean
        if (cond_type != AST_TYPE_BOOLEAN)
        {
            return ERR_SEM_TYPE;
        }

        BlockInfo then_info;
        BlockInfo else_info;

        res = analyze_branch(cntxt, curr->as.if_stmt.then_block, &then_info);
        if (res != SEM_OK)
        {
            return res;
        }
        res = analyze_branch(cntxt, curr->as.if_stmt.else_block, &else_info);
        if (res != SEM_OK)
        {
            return res;
        }

        // if ako posledny prikaz: kazda vetva konci return alebo ma vysledok Unit
        bool then_ok = then_info.always_returns || then_info.result == AST_TYPE_UNIT;
        bool else_ok = else_info.always_returns || else_info.result == AST_TYPE_UNIT;
        info->always_returns = then_info.always_returns && else_info.always_returns;
        info->result = (then_ok && else_ok) ? AST_TYPE_UNIT : AST_TYPE_UNKNOWN;
        return SEM_OK;
    }

    case AST_WHILE: {
        AstType cond_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.while_stmt.condition, &cond_type);
        if (res != SEM_OK)
        {
            return res;
        }

        // podmienka vo while musi mat typ boolean
        if (cond_type != AST_TYPE_BOOLEAN)
        {
            return ERR_SEM_TYPE;
        }

        BlockInfo body_info;
        res = analyze_branch(cntxt, curr->as.while_stmt.body, &body_info);
        if (res != SEM_OK)
        {
            return res;
        }

        // vysledok cyklu je vzdy Unit
        return SEM_OK;
    }

    case AST_EXPR_STMT: {
        if (curr->as.expr_stmt.expression == NULL)
        {
            return SEM_OK;
        }
        AstType expr_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.expr_stmt.expression, &expr_type);
        if (res != SEM_OK)
        {
            return res;
        }
        info->result = expr_type;
        return SEM_OK;
    }

    // vyraz/volanie priamo ako prikaz
    case AST_CALL:
    case AST_IDENTIFIER:
    case AST_LITERAL:
    case AST_UNARY:
    case AST_BINARY: {
        AstType expr_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr, &expr_type);
        if (res != SEM_OK)
        {
            return res;
        }
        info->result = expr_type;
        return SEM_OK;
    }

    default:
        return ERR_INTERNAL;
    }
}

// zoznam prikazov; vysledok = vysledok posledneho prikazu
static SemanticResult analyze_stmt_list(SemanticContext *cntxt, AstNode *stmts, BlockInfo *info)
{
    if (!cntxt || !info)
    {
        return ERR_INTERNAL;
    }

    info->result = AST_TYPE_UNIT;
    info->always_returns = false;

    for (AstNode *curr = stmts; curr != NULL; curr = curr->next)
    {
        BlockInfo si;
        SemanticResult res = analyze_single(cntxt, curr, &si);
        if (res != SEM_OK)
        {
            return res;
        }
        info->result = si.result;
        if (si.always_returns)
        {
            info->always_returns = true; // return uprostred bloku
        }
    }

    return SEM_OK;
}

// vlastna analyza funkcie
static SemanticResult analyze_function_body(SemanticContext *cntxt, AstNode *fn, SymTableItem *sym)
{
    cntxt->has_explicit_ret = fn->as.function.has_return_type;
    cntxt->current_func_ret = fn->as.function.has_return_type ? fn->as.function.return_type : AST_TYPE_UNKNOWN;
    cntxt->has_return_stmt = false;

    // scope pre parametre
    SemanticResult res = scope_push(cntxt);
    if (res != SEM_OK)
    {
        return res;
    }

    for (AstNode *param = fn->as.function.params; param; param = param->next)
    {
        const char *param_name = param->as.parameter.name;
        if (!param_name)
        {
            return ERR_INTERNAL;
        }

        if (symtable_search(cntxt->current_scope->table, param_name) != NULL)
        {
            return ERR_SEM_REDEF;
        }
        param->as.parameter.id = ++cntxt->var_counter;
        SymTableItem item = {.key = (char *)param_name,
                             .data_type = param->as.parameter.type,
                             .is_function = false,
                             .is_mutable = false, // parameter je nemodifikovatelny
                             .is_main = false,
                             .has_explicit_type = true,
                             .param_count = 0,
                             .param_types = NULL,
                             .decl = param};

        if (!symtable_insert(&cntxt->current_scope->table, item))
        {
            return ERR_INTERNAL;
        }
    }

    BlockInfo info = {AST_TYPE_UNIT, false};
    if (fn->as.function.body != NULL)
    {
        res = analyze_stmt_list(cntxt, fn->as.function.body, &info);
        if (res != SEM_OK)
        {
            return res;
        }
    }

    // vyhodnotenie navratoveho typu
    AstType final_type;
    if (fn->as.function.has_return_type)
    {
        final_type = fn->as.function.return_type;
        // pri explicitnom Unit sa vysledok tela zahodi
        if (final_type != AST_TYPE_UNIT && !info.always_returns)
        {
            if (!is_value_type(info.result) || !assignable(final_type, info.result))
            {
                return ERR_SEM_TYPE;
            }
        }
    }
    else
    {
        // bez explicitneho typu sa odvodi z vysledku tela
        if (cntxt->has_return_stmt || !is_value_type(info.result))
        {
            return ERR_SEM_TYPE;
        }
        final_type = info.result;
    }

    sym->data_type = final_type;
    fn->inferred_type = final_type;
    return SEM_OK;
}

// analyza funkcie s ulozenim/obnovenim kontextu
static SemanticResult analyze_function(SemanticContext *cntxt, AstNode *fn)
{
    if (!cntxt || !fn || fn->kind != AST_FUNCTION)
    {
        return ERR_INTERNAL;
    }

    SymTableItem *sym = symtable_search(cntxt->global_table, fn->as.function.name);
    if (!sym)
    {
        return ERR_INTERNAL;
    }
    if (sym->state == 2)
    {
        return SEM_OK; // uz analyzovana
    }
    if (sym->state == 1)
    {
        return ERR_SEM_TYPE; // rekurzia bez explicitneho typu
    }
    sym->state = 1;

    // ulozenie kontextu volajucej funkcie
    ScopeNode *saved_scope = cntxt->current_scope;
    AstType saved_ret = cntxt->current_func_ret;
    bool saved_explicit = cntxt->has_explicit_ret;
    bool saved_has_return = cntxt->has_return_stmt;
    cntxt->current_scope = NULL;

    SemanticResult res = analyze_function_body(cntxt, fn, sym);

    // uvolnenie vsetkych scopov tejto funkcie (aj pri chybe)
    while (cntxt->current_scope)
    {
        scope_pop(cntxt);
    }

    // obnovenie kontextu
    cntxt->current_scope = saved_scope;
    cntxt->current_func_ret = saved_ret;
    cntxt->has_explicit_ret = saved_explicit;
    cntxt->has_return_stmt = saved_has_return;

    if (res == SEM_OK)
    {
        sym->state = 2;
    }
    return res;
}

SemanticResult semantic_analyze(SemanticContext *cntxt, AstNode *root)
{
    if (!cntxt || !root || root->kind != AST_PROGRAM)
    {
        return ERR_INTERNAL;
    }

    SemanticResult res = register_functions(cntxt, root);
    if (res != SEM_OK)
    {
        return res;
    }

    for (AstNode *fn = root->as.program.functions; fn; fn = fn->next)
    {
        res = analyze_function(cntxt, fn);
        if (res != SEM_OK)
        {
            return res;
        }
    }

    return SEM_OK;
}