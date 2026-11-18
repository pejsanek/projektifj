#include "symtable.h"
#include <stdlib.h>
#include <string.h>

// Inicializácia prázdnej tabuľky symbolov
SymTable symtable_init(void)
{
  return NULL;
}

// maxi dvoch cisel
static int max(int a, int b)
{
  return (a > b) ? a : b;
}

// zistenie vysky uzla
static int get_height(struct bst_node *node)
{
  return (node == NULL) ? 0 : node->height;
}

// prava rotacia
static struct bst_node *rotate_right(struct bst_node *y)
{
  struct bst_node *x = y->left;
  struct bst_node *T2 = x->right;

  // samotna rotacie
  x->right = y;
  y->left = T2;

  // aktualizacia vysok
  y->height = max(get_height(y->left), get_height(y->right)) + 1;
  x->height = max(get_height(x->left), get_height(x->right)) + 1;

  // x je novy koren podstromu
  return x;
}

// lava rotacia
static struct bst_node *rotate_left(struct bst_node *x)
{
  struct bst_node *y = x->right;
  struct bst_node *T2 = y->left;

  // samotna rotacie
  y->left = x;
  x->right = T2;

  // aktualizacia vysok
  x->height = max(get_height(y->left), get_height(y->right)) + 1;
  y->height = max(get_height(x->left), get_height(x->right)) + 1;

  // y je novy koren podstromu
  return y;
}
// rekurzivne uvolnenie tabulky symbolov
void symtable_free(SymTable table)
{
  if (table == NULL)
    return;
  symtable_free(table->left);
  symtable_free(table->right);
  free(table->data.key);
  free(table);
}

// vyhladavanie v avl strome
SymTableItem *symtable_search(SymTable table, const char *key)
{
  if (table == NULL)
  {
    return NULL;
  }

  int cmp = strcmp(key, table->data.key);

  if (cmp == 0)
  {
    // najdeny kluc
    return &(table->data);
  }
  else if (cmp < 0)
  {
    // kluc je mensi -> lavy podstrom
    return symtable_search(table->left, key);
  }
  else
  {
    // kluc je vacsi -> pravy podstrom
    return symtable_search(table->right, key);
  }
}