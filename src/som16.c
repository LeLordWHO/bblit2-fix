// Tela "Som" em 16:9: contas puras (ver som16.h)
#include "som16.h"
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

int s16_parse(const char *text, S16_LAYOUT *L) {
    memset(L, 0, sizeof *L);
    char sec[16] = "", line[256];
    unsigned got = 0, bgot[2] = { 0, 0 }, vgot = 0;     // um bit por campo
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
        } else if (!strncmp(sec, "barra", 5) && (sec[5] == '0' || sec[5] == '1') && !sec[6]) {
            int b = sec[5] - '0';
            if (!strcmp(k, "nome")) { snprintf(L->bar[b].name, sizeof L->bar[b].name, "%s", v); bgot[b] |= 1; }
            else if (!strcmp(k, "inicio") && ints(v, &L->bar[b].x0, 1)) bgot[b] |= 2;
            else if (!strcmp(k, "fim") && ints(v, &L->bar[b].x1, 1)) bgot[b] |= 4;
            else if (!strcmp(k, "faixa") && ints(v, t, 2)) { L->bar[b].strip_x = t[0]; L->bar[b].strip_y = t[1]; bgot[b] |= 8; }
            else if (!strcmp(k, "puxador_y") && ints(v, &L->bar[b].knob_y, 1)) bgot[b] |= 16;
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->bar[b].area = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot[b] |= 32; }
            else if (!strcmp(k, "menos") && ints(v, t, 4)) { L->bar[b].minus = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot[b] |= 64; }
            else if (!strcmp(k, "mais") && ints(v, t, 4)) { L->bar[b].plus = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot[b] |= 128; }
        } else if (!strcmp(sec, "voltar")) {
            if (!strcmp(k, "nome")) { snprintf(L->back.name, sizeof L->back.name, "%s", v); vgot |= 1; }
            else if (!strcmp(k, "icone") && ints(v, t, 2)) { L->back.icon_x = t[0]; L->back.icon_y = t[1]; vgot |= 2; }
            else if (!strcmp(k, "brilho") && ints(v, t, 2)) { L->back.glow_x = t[0]; L->back.glow_y = t[1]; vgot |= 4; }
            else if (!strcmp(k, "rotulo") && ints(v, t, 2)) { L->back.lbl_x = t[0]; L->back.lbl_y = t[1]; vgot |= 8; }
            else if (!strcmp(k, "rotulo_hl") && ints(v, t, 2)) { L->back.hl_x = t[0]; L->back.hl_y = t[1]; vgot |= 16; }
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->back.area = (M16_RECT){ t[0], t[1], t[2], t[3] }; vgot |= 32; }
        }
    }
    if (got != 3 || bgot[0] != 255 || bgot[1] != 255 || vgot != 63 || L->w <= 0 || L->h <= 0) return 0;
    for (int b = 0; b < 2; b++) if (L->bar[b].x1 <= L->bar[b].x0 || L->bar[b].x0 < L->bar[b].strip_x) return 0;
    return 1;
}

static int clickable(int type) { return type == 0 || type == 1 || type == 2 || type == 4 || type == 5 || type == 7; }

int s16_match(const S16_LAYOUT *L, const S16_GITEM *g, int n, int bar[2], int minus[2], int plus[2], int *back) {
    int used[64] = { 0 };
    if (n > 64) return 0;
    for (int b = 0; b < 2; b++) {
        bar[b] = minus[b] = plus[b] = -1;
        for (int i = 0; i < n; i++)
            if (g[i].type == 2 && g[i].visible && g[i].name && !strcmp(g[i].name, L->bar[b].name)) { bar[b] = i; break; }
        if (bar[b] < 0) return 0;
        used[bar[b]] = 1;
        for (int i = 0; i < n; i++) {
            if (g[i].type != 0 || !g[i].visible || g[i].link != bar[b]) continue;
            if (g[i].step < 0 && minus[b] < 0) minus[b] = i;
            else if (g[i].step > 0 && plus[b] < 0) plus[b] = i;
        }
        if (minus[b] < 0 || plus[b] < 0) return 0;
        used[minus[b]] = used[plus[b]] = 1;
    }
    *back = -1;
    for (int i = 0; i < n; i++)
        if (g[i].type == 4 && g[i].visible && g[i].name && !strcmp(g[i].name, L->back.name)) { *back = i; break; }
    if (*back < 0) return 0;
    used[*back] = 1;
    for (int i = 0; i < n; i++) if (!used[i] && g[i].visible && clickable(g[i].type)) return 0;
    return 1;
}

static float clamp01(float v) { return v == v ? (v < 0 ? 0 : v > 1 ? 1 : v) : 0; }

int s16_fill_px(const S16_LAYOUT *L, int k, float v) {
    return L->bar[k].x0 - L->bar[k].strip_x + (int)lround(clamp01(v) * (L->bar[k].x1 - L->bar[k].x0));
}

int s16_knob_cx(const S16_LAYOUT *L, int k, float v) {
    return L->bar[k].x0 + (int)lround(clamp01(v) * (L->bar[k].x1 - L->bar[k].x0));
}

static int inside(M16_RECT r, M16_FIT f, int x, int y) {
    double fx = (x - f.ox) / f.s, fy = (y - f.oy) / f.s;
    return fx >= r.x0 && fx < r.x1 && fy >= r.y0 && fy < r.y1;
}

int s16_hit(const S16_LAYOUT *L, M16_FIT f, int x, int y, int *k) {
    if (f.s <= 0) return S16_NONE;
    for (int b = 0; b < 2; b++) {
        if (inside(L->bar[b].minus, f, x, y)) { *k = b; return S16_MINUS; }
        if (inside(L->bar[b].plus, f, x, y)) { *k = b; return S16_PLUS; }
        if (inside(L->bar[b].area, f, x, y)) { *k = b; return S16_BAR; }
    }
    if (inside(L->back.area, f, x, y)) return S16_BACK;
    return S16_NONE;
}

int s16_lit_bar(const int bar[2], const int minus[2], const int plus[2], int hover) {
    if (hover < 0) return -1;
    for (int b = 0; b < 2; b++) if (hover == bar[b] || hover == minus[b] || hover == plus[b]) return b;
    return -1;
}
