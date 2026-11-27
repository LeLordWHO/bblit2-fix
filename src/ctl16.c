// Tela "Controles" em 16:9: contas puras (ver ctl16.h)
#include "ctl16.h"
#include "load16.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int ints(const char *s, int *out, int n) {       // "a,b,c" -> n inteiros
    for (int i = 0; i < n; i++) {
        char *e; long v = strtol(s, &e, 10);
        if (e == s) return 0;
        out[i] = (int)v; s = e;
        if (i < n - 1) { if (*s != ',') return 0; s++; }
    }
    return 1;
}
static int idx_of(const char *sec, const char *pre, int max) {   // "acao7" -> 7 (pre = "acao"); -1 = outra seção
    size_t lp = strlen(pre);
    if (strncmp(sec, pre, lp) || !sec[lp]) return -1;
    char *e; long v = strtol(sec + lp, &e, 10);
    return *e || v < 0 || v >= max ? -1 : (int)v;
}

int c16_parse(const char *text, C16_LAYOUT *L) {
    memset(L, 0, sizeof *L);
    char sec[16] = "", line[256];
    unsigned got = 0, lgot = 0, agot[C16_ACTIONS] = { 0 }, rgot[2] = { 0 }, ogot[C16_OPTS] = { 0 }, wgot = 0, vgot = 0;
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
        int t[4], a;
        if (!strcmp(sec, "fundo")) {
            if (!strcmp(k, "w") && ints(v, &L->w, 1)) got |= 1;
            else if (!strcmp(k, "h") && ints(v, &L->h, 1)) got |= 2;
        } else if (!strcmp(sec, "linhas")) {
            if (!strcmp(k, "nome_x") && ints(v, &L->name_x, 1)) lgot |= 1;
            else if (!strcmp(k, "tecla_x0") && ints(v, &L->key_x0, 1)) lgot |= 2;
            else if (!strcmp(k, "tecla_fim") && ints(v, &L->key_end, 1)) lgot |= 4;
            else if (!strcmp(k, "y") && ints(v, &L->row_y, 1)) lgot |= 8;
            else if (!strcmp(k, "passo") && ints(v, &L->row_pitch, 1)) lgot |= 16;
            else if (!strcmp(k, "letra") && ints(v, &L->key_cap, 1)) lgot |= 32;
            else if (!strcmp(k, "faixa") && ints(v, t, 3)) { L->band_x0 = t[0]; L->band_x1 = t[1]; L->band_h = t[2]; lgot |= 64; }
        } else if ((a = idx_of(sec, "acao", C16_ACTIONS)) >= 0) {
            if (!strcmp(k, "nome")) { snprintf(L->act[a], sizeof L->act[a], "%s", v); agot[a] |= 1; }
            else if (!strcmp(k, "desloc") && ints(v, t, 2)) { L->act_dx[a] = t[0]; L->act_dy[a] = t[1]; agot[a] |= 2; }
        } else if ((a = idx_of(sec, "rotulo", 2)) >= 0) {
            if (!strcmp(k, "nome")) { snprintf(L->label[a], sizeof L->label[a], "%s", v); rgot[a] |= 1; }
            else if (!strcmp(k, "pos") && ints(v, t, 2)) { L->label_x[a] = t[0]; L->label_y[a] = t[1]; rgot[a] |= 2; }
        } else if ((a = idx_of(sec, "opcao", C16_OPTS)) >= 0) {
            if (!strcmp(k, "nome")) { snprintf(L->opt[a].name, sizeof L->opt[a].name, "%s", v); ogot[a] |= 1; }
            else if (!strcmp(k, "caixa") && ints(v, t, 2)) { L->opt[a].box_x = t[0]; L->opt[a].box_y = t[1]; ogot[a] |= 2; }
            else if (!strcmp(k, "texto") && ints(v, t, 2)) { L->opt[a].txt_x = t[0]; L->opt[a].txt_y = t[1]; ogot[a] |= 4; }
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->opt[a].area = (M16_RECT){ t[0], t[1], t[2], t[3] }; ogot[a] |= 8; }
        } else if (!strcmp(sec, "aviso")) {
            if (!strcmp(k, "centro") && ints(v, t, 2)) { L->warn_cx = t[0]; L->warn_cy = t[1]; wgot |= 1; }
            else if (!strcmp(k, "letra") && ints(v, &L->warn_cap, 1)) wgot |= 2;
            else if (!strcmp(k, "largura") && ints(v, &L->warn_w, 1)) wgot |= 4;
        } else if (!strcmp(sec, "voltar")) {
            if (!strcmp(k, "nome")) { snprintf(L->back.name, sizeof L->back.name, "%s", v); vgot |= 1; }
            else if (!strcmp(k, "icone") && ints(v, t, 2)) { L->back.icon_x = t[0]; L->back.icon_y = t[1]; vgot |= 2; }
            else if (!strcmp(k, "brilho") && ints(v, t, 2)) { L->back.glow_x = t[0]; L->back.glow_y = t[1]; vgot |= 4; }
            else if (!strcmp(k, "rotulo") && ints(v, t, 2)) { L->back.lbl_x = t[0]; L->back.lbl_y = t[1]; vgot |= 8; }
            else if (!strcmp(k, "rotulo_hl") && ints(v, t, 2)) { L->back.hl_x = t[0]; L->back.hl_y = t[1]; vgot |= 16; }
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->back.area = (M16_RECT){ t[0], t[1], t[2], t[3] }; vgot |= 32; }
        }
    }
    if (got != 3 || lgot != 127 || wgot != 7 || vgot != 63 || L->w <= 0 || L->h <= 0) return 0;
    for (int i = 0; i < C16_ACTIONS; i++) if (agot[i] != 3) return 0;
    for (int i = 0; i < 2; i++) if (rgot[i] != 3) return 0;
    for (int i = 0; i < C16_OPTS; i++) if (ogot[i] != 15) return 0;
    if (L->row_pitch <= 0 || L->key_cap <= 0 || L->key_end <= L->key_x0 || L->band_x1 <= L->band_x0 || L->band_h <= 0) return 0;
    return 1;
}

static int find(const C16_GITEM *g, int n, int type, const char *name, const char *used) {
    for (int i = 0; i < n; i++)
        if (!used[i] && g[i].type == type && g[i].name && !strcmp(g[i].name, name)) return i;
    return -1;
}

int c16_match(const C16_LAYOUT *L, const C16_GITEM *g, int n, C16_SCREEN *S) {
    if (n <= 0 || n > 256) return 0;
    char used[256]; memset(used, 0, sizeof used);
    memset(S, 0, sizeof *S);
    int at[C16_ACTIONS], first = -1, count = 0;
    for (int a = 0; a < C16_ACTIONS; a++) {
        at[a] = find(g, n, 5, L->act[a], used);
        if (at[a] >= 0) { used[at[a]] = 1; if (first < 0) first = a; count++; }
    }
    int joy = first == 4 && count == C16_ACTIONS - 4;       // joystick: de "Saltar" em diante
    if (!(count == C16_ACTIONS || joy)) return 0;
    for (int a = first; a < C16_ACTIONS; a++) if (at[a] < 0) return 0;
    S->nrows = count;
    for (int s = 0; s < count; s++) { S->act[s] = first + s; S->row[s] = at[first + s]; }
    for (int k = 0; k < C16_OPTS; k++) { if ((S->opt[k] = find(g, n, 1, L->opt[k].name, used)) < 0) return 0; used[S->opt[k]] = 1; }
    for (int k = 0; k < 2; k++) { if ((S->label[k] = find(g, n, 3, L->label[k], used)) < 0) return 0; used[S->label[k]] = 1; }
    if ((S->back = find(g, n, 4, L->back.name, used)) < 0 || !g[S->back].visible) return 0;
    used[S->back] = 1;
    for (int i = 0; i < n; i++) {                           // outro clicável visível: é outra tela
        if (used[i] || !g[i].visible) continue;
        int t = g[i].type;
        if (t == 0 || t == 1 || t == 2 || t == 4 || t == 5 || t == 7) return 0;
    }
    return 1;
}

int c16_opt_state(int menu, int k, int visible) {
    if (!visible) return 0;
    int on = menu == 2 ? (k == 0 || k == 2) : menu == 5 ? (k == 1 || k == 2) : menu == 6 ? (k == 0 || k == 3) : 0;
    return on ? 2 : 1;
}

int c16_menu(C16_KEYS *K, int menu) {
    c16_keys_menu(K, menu);                              // outro menu também conta como troca
    return menu == 2 || menu == 5 || menu == 6;
}
void c16_keys_menu(C16_KEYS *K, int menu) {
    if (K->menu == menu) return;
    memset(K, 0, sizeof *K);
    K->menu = menu;
}

static int tlen(const char *t, int n) { return !t ? 0 : n < 0 ? (int)strlen(t) : n; }

int c16_classify(const C16_GITEM *g, const C16_SCREEN *S, int x0, int y0, int x1, const char *t, int n, int *slot) {
    int best = -1;
    for (int s = 0; s < S->nrows; s++) {                    // a vaga de y mais alto que ainda começa antes do texto
        const C16_GITEM *it = &g[S->row[s]];
        if (it->y <= y0 && y0 < it->y + it->h + 5 && x0 >= it->x - 5 && (best < 0 || it->y > g[S->row[best]].y)) best = s;
    }
    if (best >= 0) {
        *slot = best;
        const char *name = g[S->row[best]].name;
        int l = tlen(t, n);
        return name && (int)strlen(name) == l && !strncmp(name, t, (size_t)l) ? C16_T_NAME : C16_T_KEY;
    }
    *slot = -1;
    return y0 >= 450 && x1 - x0 >= 300 ? C16_T_WARN : C16_T_NONE;
}

void c16_keys_put(C16_KEYS *K, int slot, int kind, int x0, const char *t, int n, unsigned color) {
    int l = tlen(t, n);
    if (kind == C16_T_WARN) {
        if (l > (int)sizeof K->warn - 1) l = (int)sizeof K->warn - 1;
        memcpy(K->warn, t, (size_t)l); K->warn[l] = 0;
        return;
    }
    if (slot < 0 || slot >= C16_ACTIONS) return;
    if (kind == C16_T_NAME) { K->nparts[slot] = 0; return; }
    if (kind != C16_T_KEY) return;
    if (l > 23) l = 23;
    int np = K->nparts[slot], at = -1;
    for (int i = 0; i < np; i++) if (abs(K->part_x[slot][i] - x0) <= 2) { at = i; break; }
    if (at < 0) {                                           // parte nova, em ordem de x
        if (np >= C16_PARTS) return;
        at = np;
        while (at > 0 && K->part_x[slot][at - 1] > x0) {
            memcpy(K->part[slot][at], K->part[slot][at - 1], sizeof K->part[slot][at]);
            K->part_x[slot][at] = K->part_x[slot][at - 1];
            at--;
        }
        K->nparts[slot] = np + 1;
    }
    memcpy(K->part[slot][at], t, (size_t)l); K->part[slot][at][l] = 0;
    K->part_x[slot][at] = x0;
    K->color[slot] = color;
}

int c16_key_text(const C16_KEYS *K, int slot, char *out, int cap) {
    if (cap <= 0) return 0;
    out[0] = 0;
    if (slot < 0 || slot >= C16_ACTIONS) return 0;
    int n = 0;
    for (int i = 0; i < K->nparts[slot]; i++) {
        const char *p = K->part[slot][i];
        if (!*p) continue;
        if (n && n < cap - 1) out[n++] = ' ';
        for (; *p && n < cap - 1; p++) out[n++] = *p;
    }
    out[n] = 0;
    return n;
}

int c16_waiting(const C16_KEYS *K, int nrows, unsigned on) {
    if (nrows > C16_ACTIONS) nrows = C16_ACTIONS;
    unsigned col[C16_ACTIONS]; int cnt[C16_ACTIONS], nc = 0;
    for (int s = 0; s < nrows; s++) {
        if (!K->nparts[s] || !(on >> s & 1)) continue;   // linha que não se clica: a cor dela não conta
        int i = 0; while (i < nc && col[i] != K->color[s]) i++;
        if (i == nc) { col[nc] = K->color[s]; cnt[nc++] = 0; }
        cnt[i]++;
    }
    if (nc < 2) return -1;
    int maj = 0; for (int i = 1; i < nc; i++) if (cnt[i] > cnt[maj]) maj = i;
    int found = -1;
    for (int s = 0; s < nrows; s++) {
        if (!K->nparts[s] || !(on >> s & 1) || K->color[s] == col[maj]) continue;
        if (found >= 0) return -1;                         // mais de uma fora da cor: nenhuma
        found = s;
    }
    return found;
}

int c16_key_fit(int text_w, int avail_w, double *scale) {
    *scale = l16_text_scale(text_w, avail_w);
    return 1;
}

void c16_row_rect(const C16_LAYOUT *L, M16_FIT f, int slot, M16_RECT *out) {
    double cy = L->row_y + (double)slot * L->row_pitch;
    out->x0 = (int)(f.ox + L->band_x0 * f.s + 0.5); out->x1 = (int)(f.ox + L->band_x1 * f.s + 0.5);
    out->y0 = (int)(f.oy + (cy - L->band_h / 2.0) * f.s + 0.5); out->y1 = (int)(f.oy + (cy + L->band_h / 2.0) * f.s + 0.5);
}

static int in(const M16_RECT *r, double x, double y) { return x >= r->x0 && x < r->x1 && y >= r->y0 && y < r->y1; }

int c16_hit(const C16_LAYOUT *L, const C16_SCREEN *S, M16_FIT f, int x, int y, int *idx) {
    if (f.s <= 0) return C16_NONE;
    double bx = (x - f.ox) / f.s, by = (y - f.oy) / f.s;
    for (int k = 0; k < C16_OPTS; k++) if (in(&L->opt[k].area, bx, by)) { *idx = k; return C16_OPT; }
    if (in(&L->back.area, bx, by)) { *idx = 0; return C16_BACK; }
    if (bx >= L->band_x0 && bx < L->band_x1 && L->row_pitch > 0) {
        double r = (by - (L->row_y - L->row_pitch / 2.0)) / L->row_pitch;
        if (r >= 0) {
            int s = (int)r;
            if (s < S->nrows && s < C16_ACTIONS) { *idx = s; return C16_ROW; }
        }
    }
    return C16_NONE;
}
