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