/* Projekt IFJ 2026
 *  Pavol Kováčik (xkovacp00)
 *
 *  Definuje semanticky kontext, chybove kody a rozhranie semantickej analyzy.
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"
#include "symtable.h"
#include <stdbool.h>
#include <stddef.h>

typedef enum
{
    SEM_OK = 0,         // OK
    ERR_SEM_UNDEF = 3,  // nedefinovana funkcia, typ alebo premenna, chyba funkcia s anot @main
    ERR_SEM_REDEF = 4,  // nedovolena redefinicia funkcie, typu alebo premennej
    ERR_SEM_PARAMS = 5, // zly pocet alebo typ arg pri volani albo param @main
    ERR_SEM_TYPE = 6,   // typova chyba, odvodenie typu, navratovy typ alebo podmienka
    ERR_SEM_MUT = 7,    // zapis do nemodifikovanej premennej alebo formalneho param
    ERR_SEM_OTHER = 10, // ostatne semanticke chyby
    ERR_INTERNAL = 99   // interna chyba prekladaca neovplyvnena vstupnym programom
} SemanticResult;

typedef struct ScopeNode
{
    SymTable table;           // lokalna tabulka symbolov
    struct ScopeNode *parent; // ukazovatel na vonkajsi scope
} ScopeNode;

typedef struct
{
    SymTable global_table;    // globalna tabulka
    ScopeNode *current_scope; // aktualny vnoreny blok/scope
    AstType current_func_ret; // navratovy typ aktualnej funkcie
    bool has_explicit_ret;    // ci ma explicitny navratovy typ
    bool has_return_stmt;     // ci sa objavil return v aktualnej funkcii
    bool has_main;            // ci program obsahuje @main
    unsigned int var_counter;
} SemanticContext;

SemanticResult semantic_init(SemanticContext *cntxt);
void semantic_free(SemanticContext *cntxt);
SemanticResult semantic_analyze(SemanticContext *cntxt, AstNode *root);

#endif