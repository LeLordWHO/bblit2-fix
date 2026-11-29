// Contas puras do HUD (sem Windows nem OpenGL), testadas em tests/test_hud_math.c
#include "hud_math.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

// texturas do HUD da versão PT-BR (hash de desenho, igual em qualquer ajuste de "Brilho")
static const struct { unsigned long long h; int kind; } k_hud[] = {
    { 0x3ff28889dc2f9625ULL, HUD_SPRITE },   // silhueta do Taz + moldura da barra (128x64)
    { 0x6153c0570df99ae9ULL, HUD_SPRITE },   // silhueta do Pernalonga + moldura da barra (256x64)
    { 0x16463c6abc682e5cULL, HUD_BAR_FILL }, // preenchimento das barras de vida (128x8)
    { 0x6da516a4789678d7ULL, HUD_BAR_FILL },
    { 0x8a24a8a3dc058391ULL, HUD_SPRITE }, { 0xdb0a957bf8a45c7eULL, HUD_SPRITE },   // números amarelos 0..9
    { 0x5e0ceaf077778bb8ULL, HUD_SPRITE }, { 0x1cdb8f624aa4c960ULL, HUD_SPRITE },
    { 0x92580ff79274a8f4ULL, HUD_SPRITE }, { 0x593232224dc3f8c3ULL, HUD_SPRITE },
    { 0x08757f739ab6f819ULL, HUD_SPRITE }, { 0x4f1dd2973af8b13eULL, HUD_SPRITE },
    { 0xe72f6db3dc68fc82ULL, HUD_SPRITE }, { 0xf07de88f84ea054aULL, HUD_SPRITE },
    { 0x88d23ca06bc73a6cULL, HUD_SPRITE },   // %
    { 0x81186b738d5b2629ULL, HUD_SPRITE },   // espelho
    { 0xc71b14dfca3365ceULL, HUD_SPRITE },   // espelho riscado
    { 0x7052f27c1a3671b8ULL, HUD_SPRITE },   // X
    { 0xbef4c66e2a96838bULL, HUD_SPRITE },   // mira
    { 0x4c6bdfe92ed18a2dULL, HUD_SPRITE },   // relógio
    { 0x2263ff8efc8e2c56ULL, HUD_SPRITE }, { 0x48b3a3ee49d533c1ULL, HUD_SPRITE },   // medalhas
    { 0x3abd3f8592615d20ULL, HUD_SPRITE }, { 0xd60f246eed512e05ULL, HUD_SPRITE },
    { 0x59f8e33e8c711edeULL, HUD_SPRITE },   // emblema
    { 0x9f99c3526e3e26aeULL, HUD_SPRITE },   // barra laranja
    { 0x1773bbcebaff6d1fULL, HUD_SPRITE }, { 0x814438235e46e7fcULL, HUD_SPRITE },   // setas
    { 0x76e79fa1ab5f0475ULL, HUD_3D },       // claquete (textura de modelo 3D)
    { 0xcdfbd6edf13ed09eULL, HUD_3D },       // cenoura (textura de modelo 3D)
};

int hud_kind(unsigned long long h) {
    for (size_t i = 0; i < sizeof k_hud / sizeof *k_hud; i++)
        if (k_hud[i].h == h) return k_hud[i].kind;
    return HUD_NONE;
}

static unsigned rd16(const unsigned char *p) { return p[0] | p[1] << 8; }
static uint32_t rd32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr16(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void wr32(unsigned char *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> 8 * i); }

int bmp32_parse(const unsigned char *buf, size_t n, int *w, int *h, uint32_t *out) {
    if (!buf || n < 54 || buf[0] != 'B' || buf[1] != 'M') return 0;
    uint32_t off = rd32(buf + 10), hsz = rd32(buf + 14);
    int32_t bw = (int32_t)rd32(buf + 18), bh = (int32_t)rd32(buf + 22);
    unsigned bpp = rd16(buf + 28); uint32_t comp = rd32(buf + 30);
    if (hsz < 40 || bpp != 32 || (comp != 0 && comp != 3)) return 0;
    int top_down = bh < 0; if (top_down) bh = -bh;
    if (bw <= 0 || bh <= 0 || bw > 8192 || bh > 8192) return 0;
    size_t need = (size_t)bw * (size_t)bh * 4;
    if (off < 54 || off > n || n - off < need) return 0;
    *w = bw; *h = bh;
    if (!out) return 1;
    for (int y = 0; y < bh; y++) {
        const unsigned char *src = buf + off + (size_t)(top_down ? bh - 1 - y : y) * bw * 4;
        uint32_t *dst = out + (size_t)y * bw;
        for (int x = 0; x < bw; x++, src += 4)
            dst[x] = (uint32_t)src[2] | (uint32_t)src[1] << 8 | (uint32_t)src[0] << 16 | (uint32_t)src[3] << 24;
    }
    return 1;
}

size_t bmp32_build(const uint32_t *rgba, int w, int h, unsigned char *out) {
    if (w <= 0 || h <= 0) return 0;
    size_t data = (size_t)w * h * 4, total = 54 + data;
    if (!out) return total;
    memset(out, 0, 54);
    out[0] = 'B'; out[1] = 'M'; wr32(out + 2, (uint32_t)total); wr32(out + 10, 54);
    wr32(out + 14, 40); wr32(out + 18, (uint32_t)w); wr32(out + 22, (uint32_t)h);
    wr16(out + 26, 1); wr16(out + 28, 32); wr32(out + 34, (uint32_t)data);
    wr32(out + 38, 2835); wr32(out + 42, 2835);
    unsigned char *d = out + 54;
    for (size_t i = 0; i < (size_t)w * h; i++, d += 4) {
        uint32_t p = rgba[i];
        d[0] = (unsigned char)(p >> 16); d[1] = (unsigned char)(p >> 8); d[2] = (unsigned char)p; d[3] = (unsigned char)(p >> 24);
    }
    return total;
}

unsigned long long rgba_hash(const uint32_t *p, size_t n) {
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++)
        for (int b = 0; b < 4; b++) { h ^= (p[i] >> 8 * b) & 0xff; h *= 1099511628211ULL; }
    return h;
}

static int gauss_kernel(float sigma, float *k, int kmax) {          // devolve o raio; k[0..2r]
    if (sigma < 0.01f) { k[0] = 1; return 0; }
    int r = (int)ceilf(3 * sigma); if (r > kmax) r = kmax;
    float sum = 0;
    for (int i = -r; i <= r; i++) { k[i + r] = expf(-(float)(i * i) / (2 * sigma * sigma)); sum += k[i + r]; }
    for (int i = 0; i <= 2 * r; i++) k[i] /= sum;
    return r;
}

void hud_shadow_mask(const unsigned char *alpha, int w, int h, int padx, int pady, float sx, float sy, unsigned char *out) {
    int W = w + 2 * padx, H = h + 2 * pady;
    float *a = calloc((size_t)W * H, sizeof *a), *b = calloc((size_t)W * H, sizeof *b);
    float kx[129], ky[129];
    if (!a || !b) { free(a); free(b); memset(out, 0, (size_t)W * H); return; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) a[(size_t)(y + pady) * W + x + padx] = alpha[(size_t)y * w + x];
    int rx = gauss_kernel(sx, kx, 64), ry = gauss_kernel(sy, ky, 64);
    for (int y = 0; y < H; y++)                                         // horizontal: a -> b
        for (int x = 0; x < W; x++) {
            float v = 0;
            for (int i = -rx; i <= rx; i++) { int xx = x + i; if (xx >= 0 && xx < W) v += a[(size_t)y * W + xx] * kx[i + rx]; }
            b[(size_t)y * W + x] = v;
        }
    for (int y = 0; y < H; y++)                                         // vertical: b -> saída
        for (int x = 0; x < W; x++) {
            float v = 0;
            for (int i = -ry; i <= ry; i++) { int yy = y + i; if (yy >= 0 && yy < H) v += b[(size_t)yy * W + x] * ky[i + ry]; }
            int q = (int)(v + 0.5f);
            out[(size_t)y * W + x] = (unsigned char)(v > 1e-6f && q < 1 ? 1 : q > 255 ? 255 : q);
        }
    free(a); free(b);
}

int hud_fonte_action(int bmp_exists, int txt_ok, unsigned long long txt_hash, unsigned long long cur_hash) {
    if (!bmp_exists || !txt_ok) return FONTE_WRITE;
    return txt_hash == cur_hash ? FONTE_KEEP : FONTE_REWRITE;
}

// ---------------------------------------------------------------- HUD novo (A6)
float hud_fill_s(float x, float x0, float x1, float s0, float s1, float full, int right) {
    float wd = x1 - x0;
    if (!(wd > 0)) return s0;
    float lin = s0 + (x - x0) * (s1 - s0) / wd;
    if (!(full > 0) || wd > full * 1.02f) return lin;
    float k = (s1 - s0) / full;
    return right ? s1 - (x1 - x) * k : s0 + (x - x0) * k;
}

int hud_medal_parse(const char *txt, float m[4]) {
    float a, b, c, e = 1;
    int n = txt ? sscanf(txt, "%f %f %f %f", &a, &b, &c, &e) : 0;
    if (n < 3) return 0;
    if (!isfinite(a) || !isfinite(b) || !isfinite(c) || !isfinite(e)) return 0;
    if (!(a > -1 && a < 2 && b > -1 && b < 2 && c > 0 && c <= 2 && e >= 1 && e <= 2)) return 0;
    m[0] = a; m[1] = b; m[2] = c; m[3] = e;
    return 1;
}

int hud_power_parse(const char *txt, float *dy) {
    float v;
    if (!txt || sscanf(txt, "%f", &v) != 1 || !isfinite(v) || !(v > 0 && v < 0.5f)) return 0;
    *dy = v;
    return 1;
}

int hud_power_slot_of(unsigned piece, unsigned node_bugs, unsigned node_taz) {
    if (piece < 8) return 0;
    unsigned node = piece - 8;
    return node_bugs && node == node_bugs ? 1 : node_taz && node == node_taz ? 2 : 0;
}

int hud_power_visible(int w) { return w > 0; }

float hud_power_target(int w, int value) {
    if (w <= 0) return 0;
    if (value < 0) value = 0;
    if (value > 240) value = 240;
    int t = value * 80 / 240;                         // alvo inteiro, como o jogo calcula (0x4627b0)
    if (t - w > 1 || w - t > 1) return (float)w;      // o jogo ainda está andando até o alvo: fica a dele
    return value / 3.0f;
}

float hud_smooth(float cur, float target, float dt, float tau) {
    if (tau <= 0) return target;
    if (!(dt > 0)) return cur;
    return cur + (target - cur) * (1 - expf(-dt / tau));
}

float hud_power_outer_x(float anchor, float sx, float r, int right) {
    float w = r > 1 ? (r - 1) * sx : 0;
    return right ? anchor - w : anchor + w;
}

void hud_widen(float *x, int n, int k, float e) {
    if (k < 1) return;
    for (int g = 0; g + k <= n; g += k) {
        float lo = x[g], hi = x[g];
        for (int i = 1; i < k; i++) { if (x[g + i] < lo) lo = x[g + i]; if (x[g + i] > hi) hi = x[g + i]; }
        float c = (lo + hi) / 2;
        for (int i = 0; i < k; i++) x[g + i] = c + (x[g + i] - c) * e;
    }
}

void hud_medal_quad(float x0, float ax, float y0, float ay, const float m[4], float qx[2], float qy[2]) {
    float cx = x0 + ax * m[0], cy = y0 + ay * (1 - m[1]), h = m[2] * fabsf(ay) / 2;
    float hx = ax < 0 ? -h : h, hy = ay < 0 ? -h : h;
    qx[0] = cx - hx; qx[1] = cx + hx;
    qy[0] = cy - hy; qy[1] = cy + hy;
}

void rgba_half(const uint32_t *src, int w, int h, uint32_t *dst) {
    int W = w > 1 ? w / 2 : 1, H = h > 1 ? h / 2 : 1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned sa = 0, sc[3] = { 0, 0, 0 }, n = 0;
        for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) {
            int sx = 2 * x + dx, sy = 2 * y + dy;
            if (sx >= w || sy >= h) continue;
            uint32_t p = src[(size_t)sy * w + sx], a = p >> 24;
            n++; sa += a;
            for (int c = 0; c < 3; c++) sc[c] += ((p >> 8 * c) & 255) * a;
        }
        uint32_t o = 0;
        if (sa) {
            for (int c = 0; c < 3; c++) o |= ((sc[c] + sa / 2) / sa) << 8 * c;
            o |= ((sa + n / 2) / n) << 24;
        }
        dst[(size_t)y * W + x] = o;
    }
}

int hud_frame_from_medal(int medal_file_ok, int is_silhouette, int medal_ok) {
    return medal_file_ok && (!is_silhouette || medal_ok);
}

void menu_color(float c[4]) {
    if (c[2] > 0.5f && c[0] < 0.35f && c[1] < 0.45f) { c[0] = 0.494f; c[1] = 0.784f; c[2] = 0.949f; }
    else if (c[0] > 0.8f && c[1] > 0.6f && c[2] < 0.35f) { c[0] = 1.0f; c[1] = 0.77f; c[2] = 0.23f; }
}

void kbd_merge(unsigned char k[256], int (*down)(int vk)) {
    static const unsigned char map[][2] = { { 0x01, 0x1B }, { 0x1C, 0x0D }, { 0xC8, 0x26 }, { 0xD0, 0x28 }, { 0xCB, 0x25 }, { 0xCD, 0x27 },
                                            { 0x3E, 0x73 },                                   // F4: menu anterior
                                            { 0x10, 'Q' }, { 0x11, 'W' }, { 0x12, 'E' }, { 0x13, 'R' },   // câmera e amigo
                                            { 0x1E, 'A' }, { 0x1F, 'S' }, { 0x20, 'D' }, { 0x21, 'F' } };  // ações
    for (size_t i = 0; i < sizeof map / sizeof *map; i++)
        if (down(map[i][1])) k[map[i][0]] |= 0x80;
}

// ---- menus da Opção 1 (M2): fita do título e cenoura no item escolhido
int menu_class(const float c[4]) {
    if (c[0] > 0.8f && c[1] > 0.8f && c[2] > 0.8f) return MN_WHITE;
    if (c[2] > 0.5f && c[0] < 0.35f && c[1] < 0.45f) return MN_BLUE;
    if (c[0] > 0.8f && c[1] > 0.6f && c[2] < 0.35f) return MN_YELLOW;
    return MN_OTHER;
}
typedef struct { float x0, y0, x1, y1, cy, h; int cls; } MN_LINE;
static float mn_overlap(const MN_LINE *a, const MN_LINE *b) {
    float l = a->x0 > b->x0 ? a->x0 : b->x0, r = a->x1 < b->x1 ? a->x1 : b->x1;
    return r - l;
}
static int mn_cmp_x(const void *a, const void *b) {
    float d = ((const MN_BOX *)a)->x0 - ((const MN_BOX *)b)->x0;
    return d < 0 ? -1 : d > 0;
}
void menu_find(const MN_BOX *g0, int n, int up, MN_RECT *title, MN_RECT *cursor) {
    MN_LINE L[48]; int nl = 0;
    memset(title, 0, sizeof *title); memset(cursor, 0, sizeof *cursor);
    if (n <= 0 || !g0) return;
    static MN_BOX g[256];                              // o jogo desenha agrupado por textura: em ordem de x, cada linha
    if (n > 256) n = 256;                              // cresce da esquerda para a direita e não se parte em pedaços
    memcpy(g, g0, sizeof *g * (size_t)n);
    qsort(g, (size_t)n, sizeof *g, mn_cmp_x);
    for (int i = 0; i < n; i++) {
        if (g[i].cls == MN_OTHER) continue;
        float h = g[i].y1 - g[i].y0, cy = (g[i].y0 + g[i].y1) / 2;
        if (h <= 0) continue;
        int k = 0;
        for (; k < nl; k++)
            if (L[k].cls == g[i].cls && fabsf(L[k].cy - cy) < 0.3f * h && g[i].x0 <= L[k].x1 + 2.5f * h && g[i].x1 >= L[k].x0 - 2.5f * h) break;
        if (k == nl) {
            if (nl == 48) continue;
            MN_LINE z = { g[i].x0, g[i].y0, g[i].x1, g[i].y1, cy, h, g[i].cls }; L[nl++] = z;
            continue;
        }
        L[k].x0 = fminf(L[k].x0, g[i].x0); L[k].x1 = fmaxf(L[k].x1, g[i].x1);
        L[k].y0 = fminf(L[k].y0, g[i].y0); L[k].y1 = fmaxf(L[k].y1, g[i].y1);
    }
    unsigned char row[48] = { 0 };                     // fileira: outra linha na mesma altura, ao lado (SIM NÃO CANCELAR,
    for (int a = 0; a < nl; a++)                       // as colunas do inventário); não entra na lista de pé
        for (int b = 0; b < nl && !row[a]; b++)
            row[a] = b != a && fabsf(L[a].cy - L[b].cy) < 0.3f * L[a].h && mn_overlap(&L[a], &L[b]) <= 0;
    float pitch = 0;                                   // passo da lista: menor distância entre uma azul e outra azul
    for (int a = 0; a < nl; a++)                       // ou amarela empilhadas (duas amarelas são as dicas de baixo)
        for (int b = a + 1; b < nl; b++) {
            int ok = (L[a].cls == MN_BLUE && (L[b].cls == MN_BLUE || L[b].cls == MN_YELLOW)) || (L[b].cls == MN_BLUE && L[a].cls == MN_YELLOW);
            if (!ok || row[a] || row[b] || mn_overlap(&L[a], &L[b]) <= 0) continue;
            float d = fabsf(L[a].cy - L[b].cy);
            if (d > 0.3f * L[a].h && d <= 2.5f * L[a].h && (pitch == 0 || d < pitch)) pitch = d;
        }
    int cur = -1; float best = 1e30f;                  // item escolhido: amarelo junto de um azul, a até um passo
    for (int y = 0; y < nl; y++) {
        if (L[y].cls != MN_YELLOW || row[y]) continue;
        for (int b = 0; b < nl; b++) {
            if (L[b].cls != MN_BLUE || row[b] || mn_overlap(&L[y], &L[b]) <= 0) continue;
            float d = fabsf(L[y].cy - L[b].cy);
            if (d <= 2.5f * L[y].h && (pitch == 0 || d <= 1.25f * pitch) && d < best) { best = d; cur = y; }
        }
    }
    int list = cur >= 0 || pitch > 0;                  // lista: o item escolhido, ou azuis empilhadas
    if (cur >= 0) { cursor->ok = 1; cursor->x0 = L[cur].x0; cursor->y0 = L[cur].y0; cursor->x1 = L[cur].x1; cursor->y1 = L[cur].y1; }
    if (!list) return;
    int top = -1;                                      // linha de cima da lista (na tela) e largura dela toda
    MN_LINE span = { 1e30f, 0, -1e30f, 0, 0, 0, 0 };
    for (int b = 0; b < nl; b++) {
        if ((L[b].cls != MN_BLUE || row[b]) && b != cur) continue;
        if (top < 0 || (up ? L[b].cy > L[top].cy : L[b].cy < L[top].cy)) top = b;
        span.x0 = fminf(span.x0, L[b].x0); span.x1 = fmaxf(span.x1, L[b].x1);
    }
    unsigned char item[48] = { 0 };                    // branca a até 1,1 passo da lista: é item (piscando), não título
    for (int w = 0; w < nl; w++) {
        if (L[w].cls != MN_WHITE || pitch <= 0 || mn_overlap(&L[w], &span) <= 0) continue;
        for (int b = 0; b < nl && !item[w]; b++)
            item[w] = (L[b].cls == MN_BLUE || b == cur) && fabsf(L[w].cy - L[b].cy) <= 1.1f * pitch;
    }
    int tt = -1; best = 1e30f;                         // título: branco sozinho logo acima da lista
    for (int w = 0; w < nl; w++) {
        if (L[w].cls != MN_WHITE || item[w] || mn_overlap(&L[w], &span) <= 0) continue;
        float d = up ? L[w].cy - L[top].cy : L[top].cy - L[w].cy;
        if (d <= 0 || d > 3.2f * L[w].h || (pitch > 0 && d < 1.15f * pitch)) continue;
        int alone = 1;
        for (int o = 0; o < nl && alone; o++)
            alone = o == w || L[o].cls != MN_WHITE || item[o] || fabsf(L[o].cy - L[w].cy) > 1.6f * L[w].h || mn_overlap(&L[o], &L[w]) <= 0;
        if (alone && d < best) { best = d; tt = w; }
    }
    if (tt >= 0) { title->ok = 1; title->x0 = L[tt].x0; title->y0 = L[tt].y0; title->x1 = L[tt].x1; title->y1 = L[tt].y1; }
}
static float mn_ink_cy(const MN_RECT *r, int up) {   // meio da tinta: linhas 7..15 da célula de 16, de cima para baixo
    float h = r->y1 - r->y0;
    return up ? r->y1 - h * 11 / 16.f : r->y0 + h * 11 / 16.f;
}
void menu_ribbon_quad(const MN_RECT *t, int up, float q[6]) {
    float h = t->y1 - t->y0, bh = 0.85f * h, Q = bh * 128 / 72, k = Q / 128, pad = 0.5f * bh, cy = mn_ink_cy(t, up);
    q[0] = t->x0 - pad - 40 * k; q[1] = t->x1 + pad + 40 * k;    // a faixa da frente começa no x 40 da textura
    q[2] = cy - Q / 2; q[3] = cy + Q / 2;
    q[4] = q[0] + 128 * k; q[5] = q[1] - 128 * k;
    if (q[4] > q[5]) q[4] = q[5] = (q[0] + q[1]) / 2;
}
void menu_carrot_quad(const MN_RECT *c, int up, float phase, float q[4]) {
    float h = c->y1 - c->y0, Q = 1.5f * h, cy = mn_ink_cy(c, up);
    float bob = 0.05f * h * (0.5f - 0.5f * cosf(6.2831853f * phase));
    q[0] = c->x0 - 0.2f * h - Q * 124 / 128 - bob; q[1] = q[0] + Q;   // a ponta (x 124 da textura) fica antes da letra
    q[2] = cy - Q / 2; q[3] = cy + Q / 2;
}
static int mn_has(const char *s, const char *w) {     // w (minúsculas) aparece em s, sem diferença de maiúsculas
    for (; *s; s++) {
        int i = 0;
        while (w[i] && s[i] && (s[i] | 0x20) == w[i]) i++;
        if (!w[i]) return 1;
    }
    return 0;
}
int menu_font_swap(const char *face) {
    if (!face || !*face || mn_has(face, "key")) return 0;
    return mn_has(face, "brady") || mn_has(face, "adelaid");
}
int menu_font_width(int orig_cx, int new_cx, int new_ave) {
    if (orig_cx <= 0 || new_cx <= 0 || new_ave <= 0 || new_cx <= orig_cx) return 0;
    int w = (int)floor((double)new_ave * orig_cx / new_cx);
    return w < 1 ? 1 : w;
}
int menu_font_weight(int orig_cx, int new_cx) {
    return orig_cx > 0 && new_cx > 0 && new_cx * 100 > orig_cx * 103 ? 700 : 400;
}
int menu_font_dy(int mode, float cap_o, float cell_o, float cap_n, float cell_n) {
    float k = mode == MN_DT_VCENTER ? 0.5f : mode == MN_DT_BOTTOM ? 1.0f : 0.0f;   // onde a célula começa no retângulo
    return (int)floorf((cap_o - k * cell_o) - (cap_n - k * cell_n) + 0.5f);
}
void menu_fit_row(float h, float cap, float inkb, float *dy, float *scale) {
    float e = inkb - cap;
    *dy = 0; *scale = 1.0f;
    if (!(h > 0) || !(e > 0)) return;
    if (e <= h) { *dy = (h - e) / 2 - cap; return; }
    *scale = h / e; *dy = -cap * *scale;
}
int menu_carrot_clear(const MN_BOX *g, int n, const MN_RECT *c, int up) {
    if (!c->ok) return 0;
    float q[4]; menu_carrot_quad(c, up, 0, q);
    float Q = q[1] - q[0], cy = (q[2] + q[3]) / 2;
    float vx0 = q[0] + 0.04f * Q - 0.05f * (c->y1 - c->y0);       // parte visível (com o vaivém de 0,05 h para a esquerda)
    float vx1 = q[0] + 0.98f * Q, vy0 = cy - 0.2f * Q, vy1 = cy + 0.2f * Q;
    for (int i = 0; i < n; i++) {
        float h = g[i].y1 - g[i].y0, gy = (g[i].y0 + g[i].y1) / 2;
        if (gy >= c->y0 && gy <= c->y1 && g[i].x0 >= c->x0 - 0.5f && g[i].x1 <= c->x1 + 0.5f) continue;   // a própria linha
        float iy0 = up ? g[i].y1 - h * 15 / 16.f : g[i].y0 + h * 4 / 16.f;     // tinta: linhas 4..15 da célula
        float iy1 = up ? g[i].y1 - h * 4 / 16.f : g[i].y0 + h * 15 / 16.f;
        if (g[i].x1 > vx0 && g[i].x0 < vx1 && iy1 > vy0 && iy0 < vy1) return 0;
    }
    return 1;
}
