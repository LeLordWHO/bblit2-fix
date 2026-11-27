// Menu principal em 16:9: funções puras (ver menu16.h)
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "menu16.h"

static int two(const char *v, int *a, int *b) { return sscanf(v, "%d , %d", a, b) == 2; }

int m16_parse(const char *text, M16_LAYOUT *L) {
    memset(L, 0, sizeof *L);
    int cur = -2;                                     // -1 = [fundo], 0.. = [itemN]
    const char *p = text;
    while (p && *p) {
        const char *e = p; while (*e && *e != '\n') e++;
        char line[160]; int n = (int)(e - p); if (n > 159) n = 159;
        memcpy(line, p, (size_t)n); line[n] = 0;
        while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
        p = *e ? e + 1 : e;
        if (!n || line[0] == ';') continue;
        if (line[0] == '[') {
            int k;
            if (!strcmp(line, "[fundo]")) cur = -1;
            else if (sscanf(line, "[item%d]", &k) == 1 && k >= 0 && k < M16_ITEMS) { cur = k; if (k + 1 > L->n) L->n = k + 1; }
            else cur = -2;
            continue;
        }
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0; const char *key = line, *val = eq + 1;
        if (cur == -1) {
            if (!strcmp(key, "w")) L->w = atoi(val);
            else if (!strcmp(key, "h")) L->h = atoi(val);
        } else if (cur >= 0) {
            M16_ITEM *it = &L->it[cur];
            if (!strcmp(key, "nome")) { strncpy(it->name, val, sizeof it->name - 1); it->name[sizeof it->name - 1] = 0; }
            else if (!strcmp(key, "icone")) two(val, &it->icon_x, &it->icon_y);
            else if (!strcmp(key, "brilho")) two(val, &it->glow_x, &it->glow_y);
            else if (!strcmp(key, "rotulo")) two(val, &it->lbl_x, &it->lbl_y);
            else if (!strcmp(key, "rotulo_hl")) two(val, &it->hl_x, &it->hl_y);
            else if (!strcmp(key, "area")) sscanf(val, "%d , %d , %d , %d", &it->area.x0, &it->area.y0, &it->area.x1, &it->area.y1);
        }
    }
    if (L->w <= 0 || L->h <= 0 || L->n <= 0) { L->n = 0; return 0; }
    for (int i = 0; i < L->n; i++) if (!L->it[i].name[0] || L->it[i].area.x1 <= L->it[i].area.x0 || L->it[i].area.y1 <= L->it[i].area.y0) { L->n = 0; return 0; }
    return L->n;
}

static long rd32(const unsigned char *p) { return (long)(p[0] | p[1] << 8 | p[2] << 16 | (unsigned long)p[3] << 24); }
static int bmp_read(const unsigned char *f, long size, M16_IMG *out, int need32) {
    memset(out, 0, sizeof *out);
    if (!f || size < 54 || f[0] != 'B' || f[1] != 'M') return 0;
    long off = rd32(f + 10), w = rd32(f + 18), h = rd32(f + 22);
    int bpp = f[28] | f[29] << 8, comp = (int)rd32(f + 30);
    int topdown = h < 0; if (topdown) h = -h;
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || comp != 0 || (bpp != 32 && (need32 || bpp != 24))) return 0;
    long stride = ((w * bpp / 8) + 3) & ~3L;
    if (off < 54 || off + stride * h > size) return 0;
    out->px = malloc((size_t)w * h * 4); if (!out->px) return 0;
    out->w = (int)w; out->h = (int)h;
    for (long y = 0; y < h; y++) {
        const unsigned char *s = f + off + stride * (topdown ? y : h - 1 - y);
        unsigned char *d = out->px + (size_t)y * w * 4;
        for (long x = 0; x < w; x++) {
            if (bpp == 32) memcpy(d + x * 4, s + x * 4, 4);
            else { d[x * 4] = s[x * 3]; d[x * 4 + 1] = s[x * 3 + 1]; d[x * 4 + 2] = s[x * 3 + 2]; d[x * 4 + 3] = 255; }
        }
    }
    return 1;
}
int m16_bmp32(const unsigned char *file, long size, M16_IMG *out) { return bmp_read(file, size, out, 1); }
int m16_bmp_any(const unsigned char *file, long size, M16_IMG *out) { return bmp_read(file, size, out, 0); }
void m16_free(M16_IMG *im) { free(im->px); im->px = NULL; im->w = im->h = 0; }

// pesos de cada pixel de src em cada pixel de dst ao longo de um eixo (área coberta), em listas compactas
typedef struct { int first, n; float *w; } AXW;
static AXW *axis_weights(int sn, int dn) {
    AXW *a = calloc((size_t)dn, sizeof *a); if (!a) return NULL;
    double r = (double)sn / dn;
    for (int i = 0; i < dn; i++) {
        if (r < 1) {                                   // ampliação (4K): bilinear entre os dois pixels mais perto
            double c = (i + 0.5) * r - 0.5;
            if (c < 0) c = 0; else if (c > sn - 1) c = sn - 1;
            int c0 = (int)floor(c); float f = (float)(c - c0);
            if (c0 >= sn - 1) { c0 = sn - 1; f = 0; }
            a[i].first = c0; a[i].n = f > 0 ? 2 : 1; a[i].w = malloc(sizeof(float) * 2);
            if (!a[i].w) { a[i].n = 0; continue; }
            a[i].w[0] = 1 - f; a[i].w[1] = f;
            continue;
        }
        double s0 = i * r, s1 = (i + 1) * r;           // redução: área de [s0, s1) que cada pixel de origem cobre
        int a0 = (int)floor(s0), a1 = (int)ceil(s1);
        if (a1 > sn) a1 = sn;
        if (a1 <= a0) a1 = a0 + 1;
        a[i].first = a0; a[i].n = a1 - a0; a[i].w = malloc(sizeof(float) * (size_t)a[i].n);
        if (!a[i].w) { a[i].n = 0; continue; }
        double tot = 0;
        for (int k = 0; k < a[i].n; k++) {
            double p0 = a0 + k, p1 = p0 + 1, w = (p1 < s1 ? p1 : s1) - (p0 > s0 ? p0 : s0);
            a[i].w[k] = (float)(w < 0 ? 0 : w); tot += a[i].w[k];
        }
        for (int k = 0; k < a[i].n; k++) a[i].w[k] = tot > 0 ? (float)(a[i].w[k] / tot) : 0;
    }
    return a;
}
static void axis_free(AXW *a, int n) { if (!a) return; for (int i = 0; i < n; i++) free(a[i].w); free(a); }

void m16_scale(const M16_IMG *src, M16_IMG *dst) {
    AXW *ax = axis_weights(src->w, dst->w), *ay = axis_weights(src->h, dst->h);
    float *row = malloc(sizeof(float) * 4 * (size_t)src->w);
    if (!ax || !ay || !row) { axis_free(ax, dst->w); axis_free(ay, dst->h); free(row); return; }
    for (int y = 0; y < dst->h; y++) {
        memset(row, 0, sizeof(float) * 4 * (size_t)src->w);
        for (int k = 0; k < ay[y].n; k++) {
            const unsigned char *s = src->px + (size_t)(ay[y].first + k) * src->w * 4; float w = ay[y].w[k];
            for (int i = 0; i < src->w * 4; i++) row[i] += w * s[i];
        }
        unsigned char *d = dst->px + (size_t)y * dst->w * 4;
        for (int x = 0; x < dst->w; x++) {
            float c[4] = { 0, 0, 0, 0 };
            for (int k = 0; k < ax[x].n; k++) { const float *s = row + (size_t)(ax[x].first + k) * 4; float w = ax[x].w[k];
                c[0] += w * s[0]; c[1] += w * s[1]; c[2] += w * s[2]; c[3] += w * s[3]; }
            for (int j = 0; j < 4; j++) { int v = (int)(c[j] + 0.5f); d[x * 4 + j] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); }
        }
    }
    free(row); axis_free(ax, dst->w); axis_free(ay, dst->h);
}

void m16_over(M16_IMG *dst, const M16_IMG *src, int x, int y) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + src->w > dst->w ? dst->w : x + src->w, y1 = y + src->h > dst->h ? dst->h : y + src->h;
    for (int yy = y0; yy < y1; yy++) {
        const unsigned char *s = src->px + ((size_t)(yy - y) * src->w + (x0 - x)) * 4;
        unsigned char *d = dst->px + ((size_t)yy * dst->w + x0) * 4;
        for (int xx = x0; xx < x1; xx++, s += 4, d += 4) {
            int ia = 255 - s[3];
            if (s[3] == 0) continue;
            for (int j = 0; j < 3; j++) { int v = s[j] + d[j] * ia / 255; d[j] = (unsigned char)(v > 255 ? 255 : v); }
            { int v = s[3] + d[3] * ia / 255; d[3] = (unsigned char)(v > 255 ? 255 : v); }
        }
    }
}

M16_FIT m16_fit(int w, int h, int W, int H) {
    M16_FIT f = { 1, 0, 0 };
    if (w <= 0 || h <= 0 || W <= 0 || H <= 0) return f;
    double sx = (double)W / w, sy = (double)H / h;
    f.s = sx < sy ? sx : sy;
    f.ox = (W - (int)(w * f.s + 0.5)) / 2; f.oy = (H - (int)(h * f.s + 0.5)) / 2;
    return f;
}
int m16_hit(const M16_LAYOUT *L, M16_FIT f, int x, int y) {
    double px = (x - f.ox) / f.s, py = (y - f.oy) / f.s;
    for (int i = 0; i < L->n; i++) {
        const M16_RECT *a = &L->it[i].area;
        if (px >= a->x0 && px < a->x1 && py >= a->y0 && py < a->y1) return i;
    }
    return -1;
}
void m16_center(const M16_LAYOUT *L, M16_FIT f, int i, int *x, int *y) {
    const M16_RECT *a = &L->it[i].area;
    *x = f.ox + (int)((a->x0 + a->x1) / 2.0 * f.s + 0.5); *y = f.oy + (int)((a->y0 + a->y1) / 2.0 * f.s + 0.5);
}

static int m16_clickable(int type) { return type == 0 || type == 1 || type == 4 || type == 5 || type == 7; }
int m16_match(const M16_LAYOUT *L, const M16_GITEM *g, int n, int *map) {
    if (!L || !g || !map || n <= 0 || L->n <= 0 || L->n > M16_ITEMS) return 0;
    for (int i = 0; i < L->n; i++) {
        map[i] = -1;
        for (int j = 0; j < n && map[i] < 0; j++) {
            if (g[j].type != 4 || !g[j].visible || !g[j].name || strcmp(g[j].name, L->it[i].name)) continue;
            int taken = 0;
            for (int k = 0; k < i; k++) if (map[k] == j) taken = 1;
            if (!taken) map[i] = j;
        }
        if (map[i] < 0) return 0;
    }
    int shown = 0;                                     // clicáveis visíveis: só os do pacote (todos distintos)
    for (int j = 0; j < n; j++) if (g[j].visible && m16_clickable(g[j].type)) shown++;
    return shown == L->n;
}

int m16_pick(const M16_LAYOUT *const *packs, int np, const M16_GITEM *g, int n, int *map) {
    for (int k = 0; packs && k < np; k++) if (packs[k] && m16_match(packs[k], g, n, map)) return k;
    return -1;
}

void m16_tint(M16_IMG *im, int r, int g, int b) {
    const int t[3] = { b, g, r };                      // BGRA
    for (int i = 0; i < im->w * im->h; i++)
        for (int c = 0; c < 3; c++) { unsigned char *p = im->px + i * 4 + c; *p = (unsigned char)((*p * t[c] + 127) / 255); }
}
