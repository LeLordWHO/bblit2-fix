// Tela "Vídeo" em 16:9: contas puras (ver vid16.h)
#include "vid16.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static int ints(const char *s, int *out, int n) {       // "a,b,c" -> n inteiros
    for (int i = 0; i < n; i++) {
        char *e; long v = strtol(s, &e, 10);
        if (e == s) return 0;
        out[i] = (int)v; s = e;
        if (i < n - 1) { if (*s != ',') return 0; s++; }
    }
    return 1;
}

// campos comuns de uma linha (caixinha, texto, área); bit 1, 2 e 4
static unsigned row_field(V16_ROW *r, const char *k, const char *v) {
    int t[4];
    if (!strcmp(k, "nome")) { snprintf(r->name, sizeof r->name, "%s", v); return 8; }
    if (!strcmp(k, "caixa") && ints(v, t, 2)) { r->box_x = t[0]; r->box_y = t[1]; return 1; }
    if (!strcmp(k, "texto") && ints(v, t, 2)) { r->text_x = t[0]; r->text_y = t[1]; return 2; }
    if (!strcmp(k, "area") && ints(v, t, 4)) { r->area = (M16_RECT){ t[0], t[1], t[2], t[3] }; return 4; }
    return 0;
}

int v16_parse(const char *text, V16_LAYOUT *L) {
    memset(L, 0, sizeof *L);
    char sec[16] = "", line[512];
    unsigned got = 0, rgot[V16_RES] = { 0 }, ogot[V16_OPTS] = { 0 }, ggot = 0, bgot = 0, vgot = 0;
    while (*text) {
        size_t n = strcspn(text, "\n");
        size_t m = n < sizeof line - 1 ? n : sizeof line - 1;
        memcpy(line, text, m); line[m] = 0;
        text += n + (text[n] == '\n');
        char *p = line; while (*p == ' ' || *p == '\t') p++;
        char *end = p + strlen(p); while (end > p && (end[-1] == '\r' || end[-1] == ' ')) *--end = 0;
        if (!*p || *p == ';') continue;
        if (*p == '[') { char *q = strchr(p, ']'); if (!q) return 0; *q = 0; snprintf(sec, sizeof sec, "%s", p + 1); continue; }
        char *eq = strchr(p, '='); if (!eq) continue;
        *eq = 0; const char *k = p, *v = eq + 1;
        int t[4];
        if (!strcmp(sec, "fundo")) {
            if (!strcmp(k, "w") && ints(v, &L->w, 1)) got |= 1;
            else if (!strcmp(k, "h") && ints(v, &L->h, 1)) got |= 2;
        } else if (!strncmp(sec, "res", 3) && sec[3] >= '0' && sec[3] < '0' + V16_RES && !sec[4]) {
            rgot[sec[3] - '0'] |= row_field(&L->res[sec[3] - '0'], k, v);
        } else if (!strncmp(sec, "opcao", 5) && sec[5] >= '0' && sec[5] < '0' + V16_OPTS && !sec[6]) {
            ogot[sec[5] - '0'] |= row_field(&L->opt[sec[5] - '0'], k, v);
        } else if (!strcmp(sec, "glifos")) {
            if (!strcmp(k, "letras")) { if (strlen(v) == V16_GLYPHS) { memcpy(L->gl.chars, v, V16_GLYPHS); ggot |= 1; } }
            else if (!strcmp(k, "x") && ints(v, L->gl.x, V16_GLYPHS)) ggot |= 2;
            else if (!strcmp(k, "larg") && ints(v, L->gl.w, V16_GLYPHS)) ggot |= 4;
            else if (!strcmp(k, "avanco") && ints(v, L->gl.adv, V16_GLYPHS)) ggot |= 8;
            else if (!strcmp(k, "espaco") && ints(v, &L->gl.space, 1)) ggot |= 16;
            else if (!strcmp(k, "origem") && ints(v, t, 2)) { L->gl.pen_dx = t[0]; L->gl.cap_dy = t[1]; ggot |= 32; }
        } else if (!strcmp(sec, "barra")) {
            if (!strcmp(k, "nome")) { snprintf(L->bar.name, sizeof L->bar.name, "%s", v); bgot |= 1; }
            else if (!strcmp(k, "inicio") && ints(v, &L->bar.x0, 1)) bgot |= 2;
            else if (!strcmp(k, "fim") && ints(v, &L->bar.x1, 1)) bgot |= 4;
            else if (!strcmp(k, "faixa") && ints(v, t, 2)) { L->bar.strip_x = t[0]; L->bar.strip_y = t[1]; bgot |= 8; }
            else if (!strcmp(k, "puxador_y") && ints(v, &L->bar.knob_y, 1)) bgot |= 16;
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->bar.area = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot |= 32; }
            else if (!strcmp(k, "menos") && ints(v, t, 4)) { L->bar.minus = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot |= 64; }
            else if (!strcmp(k, "mais") && ints(v, t, 4)) { L->bar.plus = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot |= 128; }
        } else if (!strcmp(sec, "voltar")) {
            if (!strcmp(k, "nome")) { snprintf(L->back.name, sizeof L->back.name, "%s", v); vgot |= 1; }
            else if (!strcmp(k, "icone") && ints(v, t, 2)) { L->back.icon_x = t[0]; L->back.icon_y = t[1]; vgot |= 2; }
            else if (!strcmp(k, "brilho") && ints(v, t, 2)) { L->back.glow_x = t[0]; L->back.glow_y = t[1]; vgot |= 4; }
            else if (!strcmp(k, "rotulo") && ints(v, t, 2)) { L->back.lbl_x = t[0]; L->back.lbl_y = t[1]; vgot |= 8; }
            else if (!strcmp(k, "rotulo_hl") && ints(v, t, 2)) { L->back.hl_x = t[0]; L->back.hl_y = t[1]; vgot |= 16; }
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->back.area = (M16_RECT){ t[0], t[1], t[2], t[3] }; vgot |= 32; }
        }
    }
    if (got != 3 || ggot != 63 || bgot != 255 || vgot != 63 || L->w <= 0 || L->h <= 0) return 0;
    for (int k = 0; k < V16_RES; k++)                   // nome nas 5 do jogo; a do monitor sem nome
        if ((rgot[k] & 7) != 7 || (k < V16_GAME_RES) != ((rgot[k] & 8) != 0)) return 0;
    for (int k = 0; k < V16_OPTS; k++) if (ogot[k] != 15) return 0;
    for (int i = 0; i < V16_GLYPHS; i++) if (L->gl.w[i] <= 0 || L->gl.adv[i] <= 0) return 0;
    if (L->bar.x1 <= L->bar.x0 || L->bar.x0 < L->bar.strip_x) return 0;
    return 1;
}

static int clickable(int type) { return type == 0 || type == 1 || type == 2 || type == 4 || type == 5 || type == 7; }
static int named(const V16_GITEM *g, int type, const char *name) { return g->type == type && g->name && !strcmp(g->name, name); }

int v16_match(const V16_LAYOUT *L, const V16_GITEM *g, int n, V16_SCREEN *S) {
    int used[96] = { 0 };
    if (n > 96) return 0;
    for (int k = 0; k < V16_GAME_RES; k++) {            // resoluções: pelo nome, visíveis ou não (o jogo esconde)
        S->res[k] = -1;
        for (int i = 0; i < n && S->res[k] < 0; i++) if (!used[i] && named(&g[i], 1, L->res[k].name)) S->res[k] = i;
        if (S->res[k] < 0) return 0;
        used[S->res[k]] = 1;
    }
    for (int k = 0; k < V16_OPTS; k++) {
        S->opt[k] = -1;
        for (int i = 0; i < n && S->opt[k] < 0; i++) if (!used[i] && g[i].visible && named(&g[i], 1, L->opt[k].name)) S->opt[k] = i;
        if (S->opt[k] < 0) return 0;
        used[S->opt[k]] = 1;
    }
    S->bar = S->minus = S->plus = S->back = -1;
    for (int i = 0; i < n && S->bar < 0; i++) if (g[i].visible && named(&g[i], 2, L->bar.name)) S->bar = i;
    if (S->bar < 0) return 0;
    used[S->bar] = 1;
    for (int i = 0; i < n; i++) {
        if (g[i].type != 0 || !g[i].visible || g[i].link != S->bar) continue;
        if (g[i].step < 0 && S->minus < 0) S->minus = i;
        else if (g[i].step > 0 && S->plus < 0) S->plus = i;
    }
    if (S->minus < 0 || S->plus < 0) return 0;
    used[S->minus] = used[S->plus] = 1;
    for (int i = 0; i < n && S->back < 0; i++) if (g[i].visible && named(&g[i], 4, L->back.name)) S->back = i;
    if (S->back < 0) return 0;
    used[S->back] = 1;
    for (int i = 0; i < n; i++) if (!used[i] && g[i].visible && clickable(g[i].type)) return 0;
    return 1;
}

static const int k_res[V16_GAME_RES][2] = { { 320, 240 }, { 512, 384 }, { 640, 480 }, { 800, 600 }, { 1024, 768 } };

int v16_native_ok(int nat_w, int nat_h) {
    if (nat_w <= 0 || nat_h <= 0) return 0;
    for (int i = 0; i < V16_GAME_RES; i++) if (k_res[i][0] == nat_w) return 0;   // o jogo marca pela largura (0x4190b0)
    return 1;
}

int v16_res_state(int k, int visible, int checked, int cur_w, int cur_h, int nat_w, int nat_h) {
    if (k >= 0 && k < V16_GAME_RES) return !visible ? (checked ? 3 : 0) : checked ? 2 : 1;
    if (k != V16_GAME_RES || !v16_native_ok(nat_w, nat_h)) return -1;
    return cur_w == nat_w && cur_h == nat_h && !checked ? 2 : 1;
}

int v16_res_text(int k, int nat_w, int nat_h, char *buf, int n) {
    int w, h;
    if (k >= 0 && k < V16_GAME_RES) { w = k_res[k][0]; h = k_res[k][1]; }
    else if (k == V16_GAME_RES && nat_w > 0 && nat_h > 0) { w = nat_w; h = nat_h; }
    else return 0;
    int r = snprintf(buf, (size_t)n, "%d x %d", w, h);
    if (r < 0 || r >= n) { if (n > 0) buf[0] = 0; return 0; }
    return r;
}

int v16_glyphs(const V16_LAYOUT *L, const char *text, int *idx, int *x, int max, int *width) {
    int n = 0, pen = 0;
    for (const char *c = text; *c && n < max; c++) {
        if (*c == ' ') { pen += L->gl.space; continue; }
        const char *q = memchr(L->gl.chars, *c, V16_GLYPHS);
        if (!q) return -1;
        idx[n] = (int)(q - L->gl.chars); x[n] = pen; pen += L->gl.adv[idx[n]]; n++;
    }
    if (width) *width = pen;
    return n;
}

static int inside(M16_RECT r, M16_FIT f, int x, int y) {
    double fx = (x - f.ox) / f.s, fy = (y - f.oy) / f.s;
    return fx >= r.x0 && fx < r.x1 && fy >= r.y0 && fy < r.y1;
}

int v16_hit(const V16_LAYOUT *L, M16_FIT f, int x, int y, int *k) {
    if (f.s <= 0) return V16_NONE;
    if (inside(L->bar.minus, f, x, y)) return V16_MINUS;
    if (inside(L->bar.plus, f, x, y)) return V16_PLUS;
    if (inside(L->bar.area, f, x, y)) return V16_BAR;
    for (int i = 0; i < V16_RES; i++) if (inside(L->res[i].area, f, x, y)) { *k = i; return V16_RES_ROW; }
    for (int i = 0; i < V16_OPTS; i++) if (inside(L->opt[i].area, f, x, y)) { *k = i; return V16_OPT_ROW; }
    if (inside(L->back.area, f, x, y)) return V16_BACK;
    return V16_NONE;
}

static float clamp01(float v) { return v == v ? (v < 0 ? 0 : v > 1 ? 1 : v) : 0; }

int v16_fill_px(const V16_LAYOUT *L, float v) {
    return L->bar.x0 - L->bar.strip_x + (int)lround(clamp01(v) * (L->bar.x1 - L->bar.x0));
}

int v16_knob_cx(const V16_LAYOUT *L, float v) {
    return L->bar.x0 + (int)lround(clamp01(v) * (L->bar.x1 - L->bar.x0));
}

float v16_brilho_barra(double valor) { return (float)((valor - V16_BRILHO_BASE) / V16_BRILHO_ESCALA); }
double v16_brilho_valor(float barra) { return barra * V16_BRILHO_ESCALA + V16_BRILHO_BASE; }
