#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>

// polozka v uzle tabulky symbolov
typedef struct
{
  char *key;        // identifikator
  int data_type;    // datovy typ
  bool is_function; // funkcia alebo premenna
} SymTableItem;

// uzol stromu
typedef struct bst_node
{
  SymTableItem data;
  int height;             // vyska uzla
  struct bst_node *left;  // l podstrom
  struct bst_node *right; // p podstrom
} *SymTable;

// operacie nad tabulkou symbolov
SymTable symtable_init(void);
SymTableItem *symtable_search(SymTable table, const char *key);
bool symtable_insert(SymTable *table, SymTableItem item);
void symtable_free(SymTable table);

#endif