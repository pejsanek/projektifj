#include "semantic.h"
#include <stdlib.h>
#include <string.h>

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

  return SEM_OK;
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

    SymTableItem item = {
        .key = fn->as.function.name,
        .data_type = (int)fn->as.function.return_type,
        .is_function = true,
        .is_mutable = false,
        .is_main = fn->as.function.is_main,
        .has_explicit_type = fn->as.function.has_return_type,
        .param_count = param_count,
        .param_types = param_types,
    };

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
  return op == TOKEN_EQUAL ||
         op == TOKEN_NOT_EQUAL ||
         op == TOKEN_LESS ||
         op == TOKEN_LESS_EQUAL ||
         op == TOKEN_GREATER ||
         op == TOKEN_GREATER_EQUAL;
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
  case AST_LITERAL:
  {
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
    default:
      return ERR_SEM_TYPE;
    }
    expr->inferred_type = *out_type;
    return SEM_OK;
  }

  case AST_IDENTIFIER:
  {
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

    *out_type = (AstType)sym->data_type;
    expr->inferred_type = *out_type;
    return SEM_OK;
  }

  case AST_UNARY:
  {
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

  case AST_BINARY:
  {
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

    // porovnavacie operatory, vratia bool, operandy musia byt rovnakeho typu
    if (is_comparison_op(op))
    {
      if (left_type != right_type || left_type == AST_TYPE_UNIT || left_type == AST_TYPE_UNKNOWN)
      {
        return ERR_SEM_TYPE;
      }
      *out_type = AST_TYPE_BOOLEAN;
      expr->inferred_type = *out_type;
      return SEM_OK;
    }

    // aritmeticke operatory (pri ret len +)
    if (op == TOKEN_PLUS || op == TOKEN_MINUS || op == TOKEN_MULTIPLY || op == TOKEN_DIVIDE)
    {
      if (left_type != right_type)
      {
        return ERR_SEM_TYPE;
      }
      if (left_type == AST_TYPE_STRING && op != TOKEN_PLUS)
      {
        return ERR_SEM_TYPE;
      }
      if (left_type != AST_TYPE_INT && left_type != AST_TYPE_DOUBLE && left_type != AST_TYPE_STRING)
      {
        return ERR_SEM_TYPE;
      }

      *out_type = left_type;
      expr->inferred_type = *out_type;
      return SEM_OK;
    }

    return ERR_SEM_TYPE;
  }

  case AST_CALL:
  {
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

      if (arg_type != fn_sym->param_types[idx])
      {
        return ERR_SEM_PARAMS;
      }
      idx++;
    }

    *out_type = (AstType)fn_sym->data_type;
    expr->inferred_type = *out_type;
    return SEM_OK;
  }
  default:
    return ERR_SEM_OTHER;
  }
}

static SemanticResult analyze_stmt(SemanticContext *cntxt, AstNode *stmt)
{
  if (!cntxt)
  {
    return ERR_INTERNAL;
  }

  for (AstNode *curr = stmt; curr != NULL; curr = curr->next)
  {
    SemanticResult res = SEM_OK;

    switch (curr->kind)
    {
    case AST_BLOCK:
    {
      res = scope_push(cntxt);
      if (res != SEM_OK)
      {
        return res;
      }

      if (curr->as.block.statements != NULL)
      {
        res = analyze_stmt(cntxt, curr->as.block.statements);
        if (res != SEM_OK)
        {
          scope_pop(cntxt);
          return res;
        }
      }

      scope_pop(cntxt);
      break;
    }

    case AST_VAR_DECL:
    {
      if (!cntxt->current_scope)
      {
        return ERR_INTERNAL;
      }

      const char *name = curr->as.var_decl.name;
      if (!name)
      {
        return ERR_INTERNAL;
      }

      // premenna/konstanta nesmie byt redefinovana v rovnakom scope
      if (cntxt->current_scope && symtable_search(cntxt->current_scope->table, name) != NULL)
      {
        return ERR_SEM_REDEF;
      }

      AstType init_type = AST_TYPE_UNKNOWN;
      if (curr->as.var_decl.initializer != NULL)
      {
        res = analyze_expr(cntxt, curr->as.var_decl.initializer, &init_type);
        if (res != SEM_OK)
        {
          return res;
        }
      }

      // overenie zhody s explicitnym typom (ak je uvedeny)
      AstType final_type = init_type;
      if (curr->as.var_decl.has_type)
      {
        final_type = curr->as.var_decl.declared_type;
        if (curr->as.var_decl.initializer != NULL && init_type != final_type)
        {
          return ERR_SEM_TYPE;
        }
      }
      else if (final_type == AST_TYPE_UNKNOWN)
      {
        return ERR_SEM_TYPE;
      }

      SymTableItem item = {
          .key = (char *)name,
          .data_type = (int)final_type,
          .is_function = false,
          .is_mutable = curr->as.var_decl.is_mutable, // true - var, false - val
          .is_main = false,
          .has_explicit_type = curr->as.var_decl.has_type,
          .param_count = 0,
          .param_types = NULL,
      };

      if (!symtable_insert(&cntxt->current_scope->table, item))
      {
        return ERR_INTERNAL;
      }
      break;
    }

    case AST_ASSIGN:
    {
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

      if (rhs_type != (AstType)sym->data_type)
      {
        return ERR_SEM_TYPE;
      }
      break;
    }

    case AST_RETURN:
    {
      cntxt->has_return_stmt = true;

      if (curr->as.return_stmt.value != NULL)
      {
        AstType ret_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.return_stmt.value, &ret_type);
        if (res != SEM_OK)
        {
          return res;
        }

        if (cntxt->current_func_ret == AST_TYPE_UNIT || ret_type != cntxt->current_func_ret)
        {
          return ERR_SEM_TYPE;
        }
      }
      else
      {
        if (cntxt->current_func_ret != AST_TYPE_UNIT)
        {
          return ERR_SEM_TYPE;
        }
      }
      break;
    }
    case AST_IF:
    {
      AstType cond_type = AST_TYPE_UNKNOWN;
      res = analyze_expr(cntxt, curr->as.if_stmt.condition, &cond_type);
      if (res != SEM_OK)
      {
        return res;
      }

      // Podmienka v if musi mat typ boolean.
      if (cond_type != AST_TYPE_BOOLEAN)
      {
        return ERR_SEM_TYPE;
      }

      if (curr->as.if_stmt.then_block != NULL)
      {
        res = analyze_stmt(cntxt, curr->as.if_stmt.then_block);
        if (res != SEM_OK)
        {
          return res;
        }
      }

      if (curr->as.if_stmt.else_block != NULL)
      {
        res = analyze_stmt(cntxt, curr->as.if_stmt.else_block);
        if (res != SEM_OK)
        {
          return res;
        }
      }

      break;
    }

    case AST_WHILE:
    {
      AstType cond_type = AST_TYPE_UNKNOWN;
      res = analyze_expr(cntxt, curr->as.while_stmt.condition, &cond_type);
      if (res != SEM_OK)
      {
        return res;
      }

      // Podmienka vo while musi mat typ boolean.
      if (cond_type != AST_TYPE_BOOLEAN)
      {
        return ERR_SEM_TYPE;
      }

      if (curr->as.while_stmt.body != NULL)
      {
        res = analyze_stmt(cntxt, curr->as.while_stmt.body);
        if (res != SEM_OK)
        {
          return res;
        }
      }

      break;
    }

    case AST_EXPR_STMT:
    {
      if (curr->as.expr_stmt.expression != NULL)
      {
        AstType expr_type = AST_TYPE_UNKNOWN;
        res = analyze_expr(cntxt, curr->as.expr_stmt.expression, &expr_type);
        if (res != SEM_OK)
        {
          return res;
        }
      }

      break;
    }
    default:
      break;
    }
  }

  return SEM_OK;
}

static SemanticResult analyze_function(SemanticContext *cntxt, AstNode *fn)
{
  if (!cntxt || !fn || fn->kind != AST_FUNCTION)
  {
    return ERR_INTERNAL;
  }

  // 1. nastavenie kontextu funkcie
  cntxt->has_explicit_ret = fn->as.function.has_return_type;
  cntxt->current_func_ret = fn->as.function.has_return_type
                                ? fn->as.function.return_type
                                : AST_TYPE_UNIT;
  cntxt->has_return_stmt = false;

  // 2. otvorenie scopu pre lok symboly
  SemanticResult res = scope_push(cntxt);
  if (res != SEM_OK)
  {
    return res;
  }

  // 3. vlozenie parametrov do scopu
  for (AstNode *param = fn->as.function.params; param; param = param->next)
  {
    const char *param_name = param->as.parameter.name;
    if (!param_name)
    {
      scope_pop(cntxt);
      return ERR_INTERNAL;
    }

    if (symtable_search(cntxt->current_scope->table, param_name) != NULL)
    {
      scope_pop(cntxt);
      return ERR_SEM_REDEF;
    }
    SymTableItem item = {
        .key = (char *)param_name,
        .data_type = (int)param->as.parameter.type,
        .is_function = false,
        .is_mutable = false,
        .is_main = false,
        .has_explicit_type = true,
        .param_count = 0,
        .param_types = NULL,
    };

    if (!symtable_insert(&cntxt->current_scope->table, item))
    {
      scope_pop(cntxt);
      return ERR_INTERNAL;
    }
  }

  // 4. analyza tela funkcie
  if (fn->as.function.body != NULL)
  {
    res = analyze_stmt(cntxt, fn->as.function.body);
    if (res != SEM_OK)
    {
      scope_pop(cntxt);
      return res;
    }
  }

  // 5. zatvorenie scopu
  res = scope_pop(cntxt);
  if (res != SEM_OK)
  {
    return res;
  }

  // 6. ak fn vracia hodnotu musi mat return
  if (cntxt->current_func_ret != AST_TYPE_UNIT && !cntxt->has_return_stmt)
  {
    return ERR_SEM_TYPE;
  }

  return SEM_OK;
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