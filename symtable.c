/* Projekt IFJ 2026
 *  Pavol Kováčik (xkovacp00)
 *
 *  Implementuje tabulku symbolov pomocou vyskovo vyvazeneho binarneho vyhladavacieho stromu (AVL).
 */

#include "symtable.h"
#include <stdlib.h>
#include <string.h>

// pomocna fn na kopirovanie
static char *copy_string(const char *src)
{
    if (!src)
    {
        return NULL;
    }
    size_t len = strlen(src) + 1;
    char *dst = malloc(len);
    if (!dst)
    {
        return NULL;
    }
    memcpy(dst, src, len);
    return dst;
}

// inicializacia prazdnej tabulky symbolov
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
    x->height = max(get_height(x->left), get_height(x->right)) + 1;
    y->height = max(get_height(y->left), get_height(y->right)) + 1;

    // y je novy koren podstromu
    return y;
}

static struct bst_node *bst_insert(struct bst_node *node, SymTableItem item, bool *success)
{
    // 1. prazdne miesto -> vytvorime novy uzol
    if (node == NULL)
    {
        if (!item.key)
        {
            *success = false;
            return NULL;
        }
        struct bst_node *new_node = malloc(sizeof(struct bst_node));
        if (new_node == NULL)
        {
            // zlyhala alokacia
            *success = false;
            return NULL;
        }

        // skopirujeme data struktury
        new_node->data = item;

        // duplikujeme kluc
        new_node->data.key = copy_string(item.key);
        if (new_node->data.key == NULL)
        {
            // kopirovanie nepreslo
            free(new_node);
            *success = false;
            return NULL;
        }

        new_node->height = 1;
        new_node->left = NULL;
        new_node->right = NULL;

        *success = true;
        return new_node;
    }

    // 2. porovnanie klucov
    int cmp = strcmp(item.key, node->data.key);

    if (cmp < 0)
    {
        // vkladanie do lava
        struct bst_node *res = bst_insert(node->left, item, success);
        if (!*success)
        {
            return node; // povodny uzol nezmeneny
        }
        node->left = res;
    }

    else if (cmp > 0)
    {
        // vkladanie do prava
        struct bst_node *res = bst_insert(node->right, item, success);
        if (!*success)
        {
            return node; // povodny uzol nezmeneny
        }
        node->right = res;
    }
    else
    {
        // kluc uz existuje
        *success = false;
        return node;
    }

    // 3. aktualizacia vysky uzla
    node->height = 1 + max(get_height(node->left), get_height(node->right));

    // 4. balancny faktor
    int balance = get_height(node->left) - get_height(node->right);

    // 5. vyvazenie, rotacie
    // LL pripad
    if ((balance > 1) && (strcmp(item.key, node->left->data.key) < 0))
    {
        return rotate_right(node);
    }

    // RR pripad
    if ((balance < -1) && (strcmp(item.key, node->right->data.key) > 0))
    {
        return rotate_left(node);
    }

    // LR pripad
    if ((balance > 1) && (strcmp(item.key, node->left->data.key) > 0))
    {
        node->left = rotate_left(node->left);
        return rotate_right(node);
    }

    // RL pripad
    if ((balance < -1) && (strcmp(item.key, node->right->data.key) < 0))
    {
        node->right = rotate_right(node->right);
        return rotate_left(node);
    }

    return node;
}

// rekurzivne uvolnenie tabulky symbolov
void symtable_free(SymTable table)
{
    if (table == NULL)
        return;
    symtable_free(table->left);
    symtable_free(table->right);
    free(table->data.key);
    free(table->data.param_types);
    free(table);
}

// vyhladavanie v avl strome
SymTableItem *symtable_search(SymTable table, const char *key)
{
    if (table == NULL || key == NULL)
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

bool symtable_insert(SymTable *table, SymTableItem item)
{
    if (table == NULL)
    {
        return false;
    }
    bool success = false;
    *table = bst_insert(*table, item, &success);
    return success;
}