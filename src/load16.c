// Tela "Carregar Jogo" em 16:9: contas puras (ver load16.h)
#include "load16.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- layout.ini
static int ints(const char *v, int *o, int n) {      // "a,b,c" -> o[0..n-1]; 1 se vieram exatamente n números
    int k = 0;
    while (k < n) {
        char *e; long x = strtol(v, &e, 10);
        if (e == v) return 0;
        o[k++] = (int)x; v = e;
        while (*v == ' ') v++;
        if (k < n) { if (*v != ',') return 0; v++; }
    }
    while (*v == ' ' || *v == '\r') v++;
    return *v == 0 || *v == ';';
}
int l16_parse(const char *text, L16_LAYOUT *L) {
    memset(L, 0, sizeof *L);
    char sec[16] = "", line[256];
    unsigned got = 0;                                  // um bit por campo obrigatório
    enum { F_W, F_H, F_PAN, F_RX, F_REND, F_RY, F_RP, F_RN, F_RC, F_BAR, F_CAR, F_TIT, F_UP, F_DOWN, F_B0 };
    unsigned bgot[L16_BUTTONS] = { 0 };               // nome, ícone, brilho, rótulo, realçado, área, apagado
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
            if (!strcmp(k, "w") && ints(v, &L->w, 1)) got |= 1u << F_W;
            else if (!strcmp(k, "h") && ints(v, &L->h, 1)) got |= 1u << F_H;
        } else if (!strcmp(sec, "painel")) {
            if (!strcmp(k, "ret") && ints(v, t, 4)) { L->panel = (M16_RECT){ t[0], t[1], t[2], t[3] }; got |= 1u << F_PAN; }
        } else if (!strcmp(sec, "linhas")) {
            if (!strcmp(k, "x") && ints(v, &L->row_x, 1)) got |= 1u << F_RX;
            else if (!strcmp(k, "fim") && ints(v, &L->row_end, 1)) got |= 1u << F_REND;
            else if (!strcmp(k, "y") && ints(v, &L->row_y, 1)) got |= 1u << F_RY;
            else if (!strcmp(k, "passo") && ints(v, &L->row_pitch, 1)) got |= 1u << F_RP;
            else if (!strcmp(k, "n") && ints(v, &L->row_n, 1)) got |= 1u << F_RN;
            else if (!strcmp(k, "letra") && ints(v, &L->row_cap, 1)) got |= 1u << F_RC;
            else if (!strcmp(k, "faixa") && ints(v, t, 2)) { L->bar_x = t[0]; L->bar_y = t[1]; got |= 1u << F_BAR; }
            else if (!strcmp(k, "cenoura") && ints(v, t, 2)) { L->carrot_x = t[0]; L->carrot_y = t[1]; got |= 1u << F_CAR; }
        } else if (!strcmp(sec, "titulo")) {
            if (!strcmp(k, "pos") && ints(v, t, 2)) { L->title_x = t[0]; L->title_y = t[1]; got |= 1u << F_TIT; }
        } else if (!strcmp(sec, "setas")) {
            if (!strcmp(k, "cima") && ints(v, t, 2)) { L->up_x = t[0]; L->up_y = t[1]; got |= 1u << F_UP; }
            else if (!strcmp(k, "baixo") && ints(v, t, 2)) { L->down_x = t[0]; L->down_y = t[1]; got |= 1u << F_DOWN; }
        } else if (!strncmp(sec, "botao", 5) && sec[5] >= '0' && sec[5] < '0' + L16_BUTTONS && !sec[6]) {
            int b = sec[5] - '0';
            if (!strcmp(k, "nome")) { snprintf(L->b[b].name, sizeof L->b[b].name, "%s", v); bgot[b] |= 1; }
            else if (!strcmp(k, "icone") && ints(v, t, 2)) { L->b[b].icon_x = t[0]; L->b[b].icon_y = t[1]; bgot[b] |= 2; }
            else if (!strcmp(k, "brilho") && ints(v, t, 2)) { L->b[b].glow_x = t[0]; L->b[b].glow_y = t[1]; bgot[b] |= 4; }
            else if (!strcmp(k, "rotulo") && ints(v, t, 2)) { L->b[b].lbl_x = t[0]; L->b[b].lbl_y = t[1]; bgot[b] |= 8; }
            else if (!strcmp(k, "rotulo_hl") && ints(v, t, 2)) { L->b[b].hl_x = t[0]; L->b[b].hl_y = t[1]; bgot[b] |= 16; }
            else if (!strcmp(k, "area") && ints(v, t, 4)) { L->b[b].area = (M16_RECT){ t[0], t[1], t[2], t[3] }; bgot[b] |= 32; }
            else if (!strcmp(k, "rotulo_off") && ints(v, t, 2)) { L->b[b].off_x = t[0]; L->b[b].off_y = t[1]; bgot[b] |= 64; }
        }
    }
    if (got != (1u << F_B0) - 1) return 0;
    for (int b = 0; b < L16_BUTTONS; b++) if ((bgot[b] & 63) != 63) return 0;
    if (!(bgot[1] & 64)) return 0;                     // o "Suprimir" apagado
    return L->w > 0 && L->h > 0 && L->row_pitch > 0 && L->row_n > 0 && L->row_n <= L16_ROWS;
}

// ---------------------------------------------------------------- itens do jogo
static int clickable(int type) { return type == 0 || type == 1 || type == 4 || type == 5 || type == 7; }
int l16_match(const L16_LAYOUT *L, const L16_GITEM *g, int n, int *map, int *list, int *arrows) {
    int lst = -1, mp[L16_BUTTONS] = { -1, -1, -1 }, ar[3], na = 0;
    for (int i = 0; i < n; i++) {
        int b = -1;
        for (int k = 0; k < L16_BUTTONS && b < 0; k++) if (g[i].name && !strcmp(g[i].name, L->b[k].name)) b = k;
        if (b >= 0 && mp[b] < 0) {
            int want = b == 1 ? 0 : 4;                     // Suprimir é texto clicável; os outros, imagem
            if (g[i].type != want || (b != 1 && !g[i].visible)) return 0;
            mp[b] = i; continue;
        }
        if (!g[i].visible || !clickable(g[i].type)) continue;
        if (g[i].type == 7) { if (lst >= 0) return 0; lst = i; continue; }
        if (g[i].type != 4 || na >= 2) return 0;          // fora os botões e a lista, só as duas setas
        ar[na++] = i;
    }
    if (lst < 0 || na != 2) return 0;
    for (int k = 0; k < L16_BUTTONS; k++) if (mp[k] < 0) return 0;
    for (int k = 0; k < L16_BUTTONS; k++) map[k] = mp[k];
    *list = lst;
    int up = g[ar[0]].y <= g[ar[1]].y ? 0 : 1;
    arrows[0] = ar[up]; arrows[1] = ar[1 - up];
    return 1;
}

// ---------------------------------------------------------------- áreas
static int inside(double x, double y, double x0, double y0, double x1, double y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
void l16_row_rect(const L16_LAYOUT *L, M16_FIT f, int r, M16_RECT *out) {
    double y0 = L->row_y - L->row_pitch / 2.0 + r * (double)L->row_pitch;
    out->x0 = f.ox + (int)(L->panel.x0 * f.s + 0.5); out->x1 = f.ox + (int)(L->panel.x1 * f.s + 0.5);
    out->y0 = f.oy + (int)(y0 * f.s + 0.5); out->y1 = f.oy + (int)((y0 + L->row_pitch) * f.s + 0.5);
}
int l16_hit(const L16_LAYOUT *L, M16_FIT f, int sw, int sh, int x, int y, int *idx) {
    if (f.s <= 0) return L16_NONE;
    double fx = (x - f.ox) / f.s, fy = (y - f.oy) / f.s;
    for (int b = 0; b < L16_BUTTONS; b++) {
        const M16_RECT *a = &L->b[b].area;
        if (inside(fx, fy, a->x0, a->y0, a->x1, a->y1)) { *idx = b; return L16_BUTTON; }
    }
    if (inside(fx, fy, L->up_x, L->up_y, L->up_x + sw, L->up_y + sh)) return L16_UP;
    if (inside(fx, fy, L->down_x, L->down_y, L->down_x + sw, L->down_y + sh)) return L16_DOWN;
    for (int r = 0; r < L->row_n; r++) {               // as mesmas contas de l16_row_rect, na janela
        M16_RECT rc; l16_row_rect(L, f, r, &rc);
        if (x >= rc.x0 && x < rc.x1 && y >= rc.y0 && y < rc.y1) { *idx = r; return L16_ROW; }
    }
    return L16_NONE;
}

// ---------------------------------------------------------------- linhas
static void rows_clear(L16_ROWSET *s, int top, int count) {
    memset(s->has, 0, sizeof s->has); memset(s->sel, 0, sizeof s->sel);
    s->top = top; s->count = count;
}
void l16_rows_set(L16_ROWSET *s, int top, int count, int r, const char *text, int n, int selected) {
    if (top != s->top || count != s->count) rows_clear(s, top, count);
    if (r < 0 || r >= L16_ROWS || !text) return;
    size_t len = n < 0 ? strlen(text) : (size_t)n;
    if (len > sizeof s->text[r] - 1) len = sizeof s->text[r] - 1;
    memcpy(s->text[r], text, len); s->text[r][len] = 0;
    s->has[r] = 1; s->sel[r] = selected != 0;
}
void l16_rows_view(L16_ROWSET *s, int top, int count, int visible) {
    if (top != s->top || count != s->count) { rows_clear(s, top, count); return; }
    for (int r = 0; r < L16_ROWS; r++) if (r >= visible || top + r >= count) s->has[r] = 0;
}

// ---------------------------------------------------------------- texto
// o jogo escreve a linha normal em azul (0xED8009) e a escolhida em azul claro quase branco (0xFDEEAF), passando
// por tons do meio ao trocar: conta como escolhida quando o vermelho também já subiu
int l16_is_selected(unsigned long c) { return (c & 0xFF) >= 0x80 && ((c >> 8) & 0xFF) >= 0xC0 && ((c >> 16) & 0xFF) >= 0xC0; }
int l16_split_pct(const char *s) {
    const char *p = NULL, *q = s;
    while ((q = strstr(q, ", ")) != NULL) { p = q; q += 2; }
    if (!p) return -1;
    const char *d = p + 2;
    if (!isdigit((unsigned char)*d)) return -1;
    while (isdigit((unsigned char)*d)) d++;
    return (d[0] == '%' && !d[1]) ? (int)(p + 2 - s) : -1;
}
double l16_text_scale(int text_w, int avail_w) {
    if (text_w <= 0 || text_w <= avail_w) return 1.0;
    return (double)avail_w / text_w;
}
