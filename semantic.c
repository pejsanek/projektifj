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