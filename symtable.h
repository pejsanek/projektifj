/* Projekt IFJ 2026
 *  Pavol Kováčik (xkovacp00)
 *
 *  Definuje datove struktury a rozhranie tabulky symbolov.
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "ast.h"
#include <stdbool.h>
#include <stddef.h>

// polozka v uzle tabulky symbolov
typedef struct
{
    char *key;              // identifikator
    AstType data_type;      // datovy typ
    bool is_function;       // funkcia(true) alebo premenna(false)
    bool is_mutable;        // true = var, false = val
    bool is_main;           // true = funkcia @main
    bool has_explicit_type; // ci bol explicitne v kode
    bool is_builtin;        // true - vstavana fn
    size_t param_count;     // pocet parametrov funkcie
    AstType *param_types;   // pole typov parametrov funkcie
    AstNode *decl;          // AST uzol funkcie (odvodenie typu)
    int state;              // 0 = neanalyzovana, 1 = rozpracovana, 2 = hotova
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