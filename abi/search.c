#include <stdlib.h>

typedef struct node {
    const void *key;
    struct node *left, *right;
} Node;
typedef int (*Compare)(const void *, const void *);

static Node **find(const void *key, Node **link, Compare cmp)
{
    while (*link) {
        int order = cmp(key, (*link)->key);
        if (!order) break;
        link = order < 0 ? &(*link)->left : &(*link)->right;
    }
    return link;
}

void *tfind(const void *key, Node *const *root, Compare cmp)
{
    return root ? *find(key, (Node **)root, cmp) : NULL;
}

void *tsearch(const void *key, Node **root, Compare cmp)
{
    if (!root) return NULL;
    Node **link = find(key, root, cmp);
    if (!*link) {
        *link = malloc(sizeof(Node));
        if (*link) **link = (Node){key, NULL, NULL};
    }
    return *link;
}

void *tdelete(const void *key, Node **root, Compare cmp)
{
    if (!root) return NULL;
    Node *parent = NULL;
    while (*root) {
        int order = cmp(key, (*root)->key);
        if (!order) break;
        parent = *root;
        root = order < 0 ? &parent->left : &parent->right;
    }
    Node *old = *root;
    if (!old) return NULL;
    if (!old->left) *root = old->right;
    else {
        Node **rightmost = &old->left;
        while ((*rightmost)->right) rightmost = &(*rightmost)->right;
        (*rightmost)->right = old->right;
        *root = old->left;
    }
    free(old);
    return parent ? (void *)parent : (void *)root;
}

typedef void (*Visit)(const void *, int, int);
static void walk(const Node *n, Visit visit, int depth)
{
    if (!n->left && !n->right) { visit(n, 3, depth); return; }
    visit(n, 0, depth);
    if (n->left) walk(n->left, visit, depth+1);
    visit(n, 1, depth);
    if (n->right) walk(n->right, visit, depth+1);
    visit(n, 2, depth);
}
void twalk(const Node *root, Visit visit)
{
    if (root && visit) walk(root, visit, 0);
}
