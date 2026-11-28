// B6: parte pura do carregador do cenário (ver cena.h)
#include "cena.h"
#include <stdlib.h>
#include <string.h>

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static int lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

int cena_sig_from_name(const char *name, unsigned long long *sig) {
    if (!name || strlen(name) != 20) return 0;
    unsigned long long v = 0;
    for (int i = 0; i < 16; i++) { int d = hexval(name[i]); if (d < 0) return 0; v = v << 4 | (unsigned)d; }
    if (name[16] != '.' || lower(name[17]) != 'b' || lower(name[18]) != 'm' || lower(name[19]) != 'p') return 0;
    if (!v) return 0;
    *sig = v;
    return 1;
}

int cena_idx_add(CENA_IDX *x, unsigned long long sig) {
    if (x->n == x->cap) {
        int nc = x->cap ? x->cap * 2 : 64;
        unsigned long long *v = realloc(x->v, (size_t)nc * sizeof *v);
        if (!v) return 0;
        x->v = v; x->cap = nc;
    }
    x->v[x->n++] = sig;
    return 1;
}
static int cmp_u64(const void *a, const void *b) {
    unsigned long long x = *(const unsigned long long *)a, y = *(const unsigned long long *)b;
    return x < y ? -1 : x > y;
}
void cena_idx_sort(CENA_IDX *x) {
    if (x->n < 2) return;
    qsort(x->v, (size_t)x->n, sizeof *x->v, cmp_u64);
    int k = 1;
    for (int i = 1; i < x->n; i++) if (x->v[i] != x->v[k - 1]) x->v[k++] = x->v[i];
    x->n = k;
}
int cena_idx_has(const CENA_IDX *x, unsigned long long sig) {
    int lo = 0, hi = x->n - 1;
    while (lo <= hi) {
        int m = lo + (hi - lo) / 2;
        if (x->v[m] == sig) return 1;
        if (x->v[m] < sig) lo = m + 1; else hi = m - 1;
    }
    return 0;
}
void cena_idx_free(CENA_IDX *x) { free(x->v); x->v = NULL; x->n = x->cap = 0; }

int cena_size_ok(int w, int h, int W, int H) { return w > 0 && h > 0 && W == 4 * w && H == 4 * h; }

CENA_TEX *cena_tab_get(CENA_TAB *t, unsigned name) {
    for (int i = 0; i < t->n; i++) if (t->e[i].name == name) return &t->e[i];
    return NULL;
}
int cena_tab_drop(CENA_TAB *t, unsigned name) {
    for (int i = 0; i < t->n; i++)
        if (t->e[i].name == name) { free(t->e[i].orig); t->e[i] = t->e[--t->n]; return 1; }
    return 0;
}
CENA_TEX *cena_tab_put(CENA_TAB *t, unsigned name, unsigned long long sig, int w, int h, int ifmt, const uint32_t *orig) {
    cena_tab_drop(t, name);
    if (w <= 0 || h <= 0 || !orig) return NULL;
    uint32_t *cp = malloc((size_t)w * h * sizeof *cp);
    if (!cp) return NULL;
    if (t->n == t->cap) {
        int nc = t->cap ? t->cap * 2 : 64;
        CENA_TEX *e = realloc(t->e, (size_t)nc * sizeof *e);
        if (!e) { free(cp); return NULL; }
        t->e = e; t->cap = nc;
    }
    memcpy(cp, orig, (size_t)w * h * sizeof *cp);
    CENA_TEX *e = &t->e[t->n++];
    e->name = name; e->sig = sig; e->w = w; e->h = h; e->ifmt = ifmt; e->orig = cp;
    return e;
}
int cena_tab_patch(CENA_TEX *e, int x, int y, int w, int h, const uint32_t *px) {
    if (!e || !px || x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > e->w || y + h > e->h) return 0;
    for (int r = 0; r < h; r++) memcpy(e->orig + (size_t)(y + r) * e->w + x, px + (size_t)r * w, (size_t)w * sizeof *px);
    return 1;
}
void cena_tab_free(CENA_TAB *t) {
    for (int i = 0; i < t->n; i++) free(t->e[i].orig);
    free(t->e); t->e = NULL; t->n = t->cap = 0;
}
