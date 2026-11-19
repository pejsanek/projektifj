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
    SymTableItem item = {
        .key = fn->as.function.name,
        .data_type = (int)fn->as.function.return_type,
        .is_function = true};

    if (!symtable_insert(&cntxt->global_table, item))
    {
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
        .key = param_name,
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