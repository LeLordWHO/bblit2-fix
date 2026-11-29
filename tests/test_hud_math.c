// Testes das contas puras do HUD (rodam no Linux, antes da compilação da DLL): bash build.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../src/hud_math.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void test_hud_kind(void) {
    CHECK(hud_kind(0x3ff28889dc2f9625ULL) == HUD_SPRITE);    // silhueta do Taz
    CHECK(hud_kind(0x6153c0570df99ae9ULL) == HUD_SPRITE);    // silhueta do Pernalonga
    CHECK(hud_kind(0x16463c6abc682e5cULL) == HUD_BAR_FILL);  // preenchimento da barra
    CHECK(hud_kind(0x6da516a4789678d7ULL) == HUD_BAR_FILL);
    CHECK(hud_kind(0xcdfbd6edf13ed09eULL) == HUD_3D);        // cenoura (modelo 3D)
    CHECK(hud_kind(0x76e79fa1ab5f0475ULL) == HUD_3D);        // claquete (modelo 3D)
    CHECK(hud_kind(0x1234ULL) == HUD_NONE);
}

static void fill(uint32_t *p, int n) { for (int i = 0; i < n; i++) p[i] = 0x01000000u * (uint32_t)(i * 37 % 256) | (uint32_t)(i * 2654435761u & 0xffffff); }

static void test_bmp_roundtrip(void) {
    uint32_t px[5 * 3], back[5 * 3]; fill(px, 15);
    size_t n = bmp32_build(px, 5, 3, NULL);
    CHECK(n == 54 + 5 * 3 * 4);
    unsigned char *buf = malloc(n);
    CHECK(bmp32_build(px, 5, 3, buf) == n);
    int w = 0, h = 0;
    CHECK(bmp32_parse(buf, n, &w, &h, NULL) == 1 && w == 5 && h == 3);
    memset(back, 0, sizeof back);
    CHECK(bmp32_parse(buf, n, &w, &h, back) == 1);
    CHECK(memcmp(px, back, sizeof px) == 0);
    // linha 0 da textura (a de baixo no OpenGL) é a primeira do arquivo (BMP de baixo para cima), em BGRA
    CHECK(buf[54] == (px[0] >> 16 & 0xff) && buf[55] == (px[0] >> 8 & 0xff) && buf[56] == (px[0] & 0xff) && buf[57] == px[0] >> 24);
    free(buf);
}

static void test_bmp_truncated(void) {
    uint32_t px[4 * 4]; fill(px, 16);
    size_t n = bmp32_build(px, 4, 4, NULL);
    unsigned char *buf = malloc(n); bmp32_build(px, 4, 4, buf);
    int w, h;
    CHECK(bmp32_parse(buf, n - 1, &w, &h, NULL) == 0);
    CHECK(bmp32_parse(buf, 20, &w, &h, NULL) == 0);
    free(buf);
}

static void test_bmp_wrong_bpp(void) {
    uint32_t px[4 * 4]; fill(px, 16);
    size_t n = bmp32_build(px, 4, 4, NULL);
    unsigned char *buf = malloc(n); bmp32_build(px, 4, 4, buf);
    buf[28] = 24; buf[29] = 0;                                // biBitCount
    int w, h;
    CHECK(bmp32_parse(buf, n, &w, &h, NULL) == 0);
    free(buf);
}

static void test_rgba_hash_differs(void) {
    uint32_t a[64], b[64]; fill(a, 64); memcpy(b, a, sizeof a);
    CHECK(rgba_hash(a, 64) == rgba_hash(b, 64));
    b[40] ^= 0x00000100u;
    CHECK(rgba_hash(a, 64) != rgba_hash(b, 64));
}

static void test_shadow_size_and_zero(void) {
    unsigned char al[8 * 4] = { 0 }, out[14 * 8 + 4];
    memset(out, 0x5a, sizeof out);
    hud_shadow_mask(al, 8, 4, 3, 2, 1.5f, 1.0f, out);
    int nz = 0; for (int i = 0; i < 14 * 8; i++) nz += out[i] != 0;
    CHECK(nz == 0);
    CHECK(out[14 * 8] == 0x5a && out[14 * 8 + 3] == 0x5a);          // não passa do tamanho com margem
}

static void test_shadow_spreads(void) {
    unsigned char al[1] = { 255 }, out[21 * 21];
    hud_shadow_mask(al, 1, 1, 10, 10, 2.0f, 2.0f, out);              // sigma 2: até 3σ = 6 há sombra, além de 4σ = 8 não
    #define O(x, y) out[(y) * 21 + (x)]
    CHECK(O(10, 10) > 0);
    CHECK(O(16, 10) > 0 && O(4, 10) > 0 && O(10, 16) > 0 && O(10, 4) > 0);
    CHECK(O(14, 14) > 0);                                              // diagonal a 5,7
    CHECK(O(19, 10) == 0 && O(10, 1) == 0 && O(0, 0) == 0 && O(20, 20) == 0);
    #undef O
}

static void test_shadow_sum(void) {
    enum { W = 10, P = 8, S = W + 2 * P };
    unsigned char al[W * W], out[S * S];
    memset(al, 255, sizeof al);
    hud_shadow_mask(al, W, W, P, P, 2.0f, 2.0f, out);
    long sum = 0; for (int i = 0; i < S * S; i++) sum += out[i];
    long want = 255L * W * W;
    CHECK(sum >= want * 98 / 100 && sum <= want * 102 / 100);
}

static void test_shadow_aniso(void) {
    unsigned char al[1] = { 255 }, out[21 * 21];
    hud_shadow_mask(al, 1, 1, 10, 10, 3.0f, 1.0f, out);              // textura esticada: mais desfoque em x
    CHECK(out[10 * 21 + 18] > 0);                                      // 8 texels em x (< 3σx = 9)
    CHECK(out[18 * 21 + 10] == 0);                                     // 8 texels em y (> 4σy = 4)
}

static void test_fonte_rewrite_on_brightness(void) {
    CHECK(hud_fonte_action(0, 0, 0, 0x1234) == FONTE_WRITE);          // sem fonte: exporta
    CHECK(hud_fonte_action(1, 1, 0x1234, 0x1234) == FONTE_KEEP);      // mesma cor: fica
    CHECK(hud_fonte_action(1, 1, 0x1234, 0x9999) == FONTE_REWRITE);   // Brilho mudou: exporta de novo (e avisa)
    CHECK(hud_fonte_action(1, 0, 0, 0x9999) == FONTE_WRITE);          // .txt sumiu ou ilegível: exporta de novo
}

// ---------------------------------------------------------------- HUD novo (A6)
#include <math.h>
static int near(float a, float b, float e) { return fabsf(a - b) <= e; }
#define FULL (79 * 3.75f)
static void test_fill_full_unchanged(void) {
    float x0 = -700, x1 = -700 + FULL;
    CHECK(near(hud_fill_s(x0, x0, x1, 0.018f, 0.982f, FULL, 0), 0.018f, 1e-4f));
    CHECK(near(hud_fill_s(x1, x0, x1, 0.018f, 0.982f, FULL, 0), 0.982f, 1e-4f));
    CHECK(near(hud_fill_s(x1, x0, x1, 0.018f, 0.982f, FULL, 1), 0.982f, 1e-4f));
}
static void test_fill_left_crop(void) {      // metade da vida: o degradê é cortado, não espremido
    float x0 = -700, x1 = -700 + FULL / 2;
    CHECK(near(hud_fill_s(x0, x0, x1, 0.018f, 0.982f, FULL, 0), 0.018f, 1e-4f));
    CHECK(near(hud_fill_s(x1, x0, x1, 0.018f, 0.982f, FULL, 0), 0.5f, 1e-4f));
}
static void test_fill_right_crop(void) {     // Taz: a ponta direita fica
    float x0 = 600, x1 = 600 + FULL / 2;
    CHECK(near(hud_fill_s(x1, x0, x1, 0.018f, 0.982f, FULL, 1), 0.982f, 1e-4f));
    CHECK(near(hud_fill_s(x0, x0, x1, 0.018f, 0.982f, FULL, 1), 0.5f, 1e-4f));
}
static void test_fill_right_mirrored(void) { // degradê desenhado espelhado
    float x0 = 600, x1 = 600 + FULL / 2;
    CHECK(near(hud_fill_s(x1, x0, x1, 0.982f, 0.018f, FULL, 1), 0.018f, 1e-4f));
    CHECK(near(hud_fill_s(x0, x0, x1, 0.982f, 0.018f, FULL, 1), 0.5f, 1e-4f));
}
static void test_fill_too_wide(void) {       // escala estranha: fica como o jogo mandou
    CHECK(near(hud_fill_s(0, 0, 400, 0.018f, 0.982f, FULL, 0), 0.018f, 1e-5f));
    CHECK(near(hud_fill_s(400, 0, 400, 0.018f, 0.982f, FULL, 0), 0.982f, 1e-5f));
    CHECK(near(hud_fill_s(100, 0, 100, 0.018f, 0.982f, 0, 0), 0.982f, 1e-5f));
    CHECK(near(hud_fill_s(5, 5, 5, 0.3f, 0.3f, FULL, 0), 0.3f, 1e-5f));          // largura 0: sem divisão por zero
}
static void test_medal_parse(void) {
    float m[4] = { 0 };
    CHECK(hud_medal_parse("0.236 0.548 0.75\n", m) == 1);
    CHECK(near(m[0], 0.236f, 1e-6f) && near(m[1], 0.548f, 1e-6f) && near(m[2], 0.75f, 1e-6f) && m[3] == 1);   // sem alargar
    CHECK(hud_medal_parse("0.278 0.54 0.75 1.2\r\n", m) == 1 && near(m[3], 1.2f, 1e-6f));
    CHECK(hud_medal_parse("0.278 0.54 0.75 0.5", m) == 0);         // não estreita
    CHECK(hud_medal_parse("0.278 0.54 0.75 3", m) == 0);
    CHECK(hud_medal_parse("0.278 0.54 0.75 inf", m) == 0);
    CHECK(hud_medal_parse("0.2 0.5", m) == 0);
    CHECK(hud_medal_parse("0.2 0.5 0", m) == 0);
    CHECK(hud_medal_parse("nan 0.5 0.7", m) == 0);
    CHECK(hud_medal_parse("3 0.5 0.7", m) == 0);
    CHECK(hud_medal_parse("", m) == 0);
    CHECK(hud_medal_parse(NULL, m) == 0);
}
static void test_widen(void) {               // silhueta alargada em volta do meio de cada quad
    float x[8] = { 0, 10, 10, 0, 100, 120, 120, 100 };
    hud_widen(x, 8, 4, 1.2f);
    CHECK(near(x[0], -1, 1e-4f) && near(x[1], 11, 1e-4f) && near(x[2], 11, 1e-4f) && near(x[3], -1, 1e-4f));
    CHECK(near(x[4], 98, 1e-4f) && near(x[5], 122, 1e-4f));
    float y[6] = { 0, 10, 10, 0, 10, 0 };
    hud_widen(y, 6, 6, 1.0f);
    CHECK(y[1] == 10 && y[0] == 0);
    hud_widen(y, 5, 4, 2.0f);                // sobra (5 com k = 4): o último fica como veio
    CHECK(near(y[0], -5, 1e-4f) && y[4] == 10);
}
static void test_medal_quad(void) {          // t = 0 embaixo da imagem, y da tela crescendo para baixo
    const float m[4] = { 0.236f, 0.548f, 0.75f, 1 };
    float qx[2], qy[2];
    hud_medal_quad(365, 522, 377, -269, m, qx, qy);
    CHECK(near(qx[0], 387.32f, 0.05f) && near(qx[1], 589.07f, 0.05f));
    CHECK(near(qy[0], 356.29f, 0.05f) && near(qy[1], 154.54f, 0.05f));
    hud_medal_quad(365, 522, 108, 269, m, qx, qy);   // eixo y para cima: t = 0 fica no y menor
    CHECK(qy[0] < qy[1] && near(qy[1] - qy[0], 201.75f, 0.05f));
}
static void test_rgba_half(void) {
    uint32_t s[8] = { 0xFFFFFFFFu, 0x00000000u, 0x80402010u, 0x80402010u,
                      0xFFFFFFFFu, 0x00000000u, 0x80402010u, 0x80402010u }, d[2] = { 0 };
    rgba_half(s, 4, 2, d);
    CHECK((d[0] >> 24) == 128);                          // metade opaca
    CHECK((d[0] & 0xFFFFFF) == 0xFFFFFF);                // branco, não cinza (o transparente não escurece)
    CHECK(d[1] == 0x80402010u);                          // igual fica igual
    uint32_t one = 0x11223344u, o2 = 0;
    rgba_half(&one, 1, 1, &o2);
    CHECK(o2 == one);
    uint32_t z[4] = { 0 }, oz = 1;
    rgba_half(z, 2, 2, &oz);
    CHECK(oz == 0);                                      // tudo transparente: zero, sem divisão por zero
}

static void test_frame_from_medal(void) {   // moldura de hd\hud\medalhao só com o medalhão que a acompanha
    CHECK(hud_frame_from_medal(1, 0, 0) == 1);   // preenchimento: não depende de medalhão
    CHECK(hud_frame_from_medal(1, 1, 1) == 1);   // silhueta com medalhão carregado
    CHECK(hud_frame_from_medal(1, 1, 0) == 0);   // silhueta sem .txt/.bmp do medalhão: fica a de hd\hud (sem alargar)
    CHECK(hud_frame_from_medal(0, 0, 1) == 0);   // arquivo da pasta ilegível
}

static void test_menu_color(void) {         // cores das letras do menu (Opção 1)
    float blue[4] = { 0, 0, 0.8f, 0.9f }, yel[4] = { 1, 0.85f, 0, 1 }, wht[4] = { 1, 1, 1, 0.5f }, red[4] = { 0.9f, 0.1f, 0.1f, 1 };
    menu_color(blue); menu_color(yel); menu_color(wht); menu_color(red);
    CHECK(near(blue[0], 0.494f, 1e-3f) && near(blue[1], 0.784f, 1e-3f) && near(blue[2], 0.949f, 1e-3f) && blue[3] == 0.9f);
    CHECK(near(yel[0], 1.0f, 1e-3f) && near(yel[1], 0.77f, 1e-3f) && near(yel[2], 0.23f, 1e-3f) && yel[3] == 1);
    CHECK(wht[0] == 1 && wht[1] == 1 && wht[2] == 1 && wht[3] == 0.5f);
    CHECK(red[0] == 0.9f && red[1] == 0.1f && red[2] == 0.1f);
}
static int g_vk[256];
static int fake_down(int vk) { return vk >= 0 && vk < 256 && g_vk[vk]; }
static void test_kbd_merge(void) {          // teclas do Windows no teclado do DirectInput (debug=1)
    unsigned char k[256] = { 0 };
    memset(g_vk, 0, sizeof g_vk);
    kbd_merge(k, fake_down);
    int any = 0; for (int i = 0; i < 256; i++) any |= k[i];
    CHECK(any == 0);
    g_vk[0x1B] = 1; g_vk[0x26] = 1;
    k[0x39] = 0x80;                          // espaço já apertado no teclado de verdade
    kbd_merge(k, fake_down);
    CHECK(k[0x01] == 0x80 && k[0xC8] == 0x80 && k[0x39] == 0x80 && k[0x1C] == 0 && k[0xD0] == 0);
    // 0.15: também F4 (menu anterior), câmera (Q W E R) e ações (A S D F), para testar de longe as telas com "voltar"
    static const int vk[][2] = { { 0x73, 0x3E }, { 'Q', 0x10 }, { 'W', 0x11 }, { 'E', 0x12 }, { 'R', 0x13 },
                                 { 'A', 0x1E }, { 'S', 0x1F }, { 'D', 0x20 }, { 'F', 0x21 } };
    for (int i = 0; i < 9; i++) {
        unsigned char k2[256] = { 0 };
        memset(g_vk, 0, sizeof g_vk); g_vk[vk[i][0]] = 1;
        kbd_merge(k2, fake_down);
        int n = 0; for (int j = 0; j < 256; j++) n += k2[j] != 0;
        CHECK(k2[vk[i][1]] == 0x80 && n == 1);
    }
}

static void mn_line(MN_BOX *g, int *n, float x, float cy, int letters, int cls) {   // linha de letras de 60 x 100
    for (int i = 0; i < letters; i++) { MN_BOX b = { x + i * 64, cy - 50, x + i * 64 + 60, cy + 50, cls }; g[(*n)++] = b; }
}
static void test_menu_class(void) {
    float w[4] = { 1, 1, 1, 1 }, b[4] = { 0, 0, 1, 1 }, y[4] = { 1, 1, 0, 1 }, r[4] = { 1, 0, 0, 1 };
    CHECK(menu_class(w) == MN_WHITE && menu_class(b) == MN_BLUE && menu_class(y) == MN_YELLOW && menu_class(r) == MN_OTHER);
}
static void test_menu_find_pause(void) {      // pausa: título branco, item amarelo e azuis embaixo, dicas amarelas longe
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -480, 360, 15, MN_WHITE);
    mn_line(g, &n, -350, 250, 11, MN_YELLOW);
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    mn_line(g, &n, -200, -20, 6, MN_BLUE);
    mn_line(g, &n, -350, -110, 11, MN_BLUE);
    mn_line(g, &n, -100, -470, 10, MN_YELLOW);
    mn_line(g, &n, -100, -560, 9, MN_YELLOW);
    menu_find(g, n, 1, &t, &c);
    CHECK(t.ok && fabsf(t.x0 + 480) < 0.5f && fabsf(t.x1 - (-480 + 14 * 64 + 60)) < 0.5f && fabsf(t.y0 - 310) < 0.5f && fabsf(t.y1 - 410) < 0.5f);
    CHECK(c.ok && fabsf(c.x0 + 350) < 0.5f && fabsf(c.y0 - 200) < 0.5f);
}
static void test_menu_find_last_item(void) {  // último item escolhido: a cenoura vai nele, não nas dicas
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    mn_line(g, &n, -350, -20, 11, MN_YELLOW);
    mn_line(g, &n, -100, -470, 10, MN_YELLOW);
    menu_find(g, n, 1, &t, &c);
    CHECK(!t.ok && c.ok && fabsf(c.y0 + 70) < 0.5f);
}
static void test_menu_find_empty(void) {       // quadro sem letras: nada, sem ler a lista
    MN_RECT t = { 1, 1, 1, 1, 1 }, c = { 1, 1, 1, 1, 1 };
    menu_find(NULL, 0, 1, &t, &c);
    CHECK(!t.ok && !c.ok);
}
static void test_menu_find_none(void) {       // texto solto (sem lista azul): nem fita nem cenoura
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -480, 360, 15, MN_WHITE);
    mn_line(g, &n, -350, 250, 11, MN_YELLOW);
    menu_find(g, n, 1, &t, &c);
    CHECK(!t.ok && !c.ok);
    n = 0; mn_line(g, &n, -480, 360, 15, MN_WHITE); mn_line(g, &n, -480, -300, 15, MN_BLUE); mn_line(g, &n, -480, -390, 15, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(!t.ok && !c.ok);                    // lista longe do branco: o branco não é título dela
}
static void test_menu_find_white_block(void) { // duas linhas brancas (uma mensagem) em cima da lista: não é título
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -480, 450, 15, MN_WHITE);
    mn_line(g, &n, -480, 360, 15, MN_WHITE);
    mn_line(g, &n, -350, 250, 11, MN_YELLOW);
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(!t.ok && c.ok);
}
static void test_menu_find_hint_near_list(void) {   // lista sem item amarelo e dica amarela logo embaixo: sem cenoura
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    mn_line(g, &n, -350, -20, 11, MN_BLUE);
    mn_line(g, &n, -300, -220, 10, MN_YELLOW);
    menu_find(g, n, 1, &t, &c);
    CHECK(!c.ok);
}
static void test_menu_find_white_item(void) {    // item branco (piscando) no alto da lista, a um passo dela: não é título
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -350, 250, 11, MN_WHITE);
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    mn_line(g, &n, -350, -20, 11, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(!t.ok);
    n = 0;                                        // eixo y para baixo: o título fica com o y menor
    mn_line(g, &n, -480, -360, 15, MN_WHITE);
    mn_line(g, &n, -350, -250, 11, MN_YELLOW);
    mn_line(g, &n, -320, -160, 10, MN_BLUE);
    mn_line(g, &n, -480, -70, 15, MN_BLUE);
    menu_find(g, n, 0, &t, &c);
    CHECK(t.ok && fabsf(t.y0 + 410) < 0.5f && c.ok);
    menu_find(g, n, 1, &t, &c);                   // com o eixo para cima o branco fica embaixo da lista: não é título
    CHECK(!t.ok);
}
static void test_menu_font_swap(void) {       // fontes do jogo trocadas pela Lilita One (a das teclas fica)
    CHECK(menu_font_swap("Brady Bunch Remastered") && menu_font_swap("BRADYBUN") && menu_font_swap("Adelaide"));
    CHECK(!menu_font_swap("Keystrokes MT") && !menu_font_swap("Arial") && !menu_font_swap("") && !menu_font_swap(NULL));
}
static void test_menu_font_dy(void) {         // a Lilita desce até o topo das maiúsculas ficar onde o da fonte do jogo ficava
    // brady bunch altura 30: topo das maiúsculas 9 px abaixo do topo da célula; Lilita altura 26: 5 px
    CHECK(menu_font_dy(MN_DT_TOP, 9, 30, 5, 26) == 4);
    CHECK(menu_font_dy(MN_DT_VCENTER, 9, 30, 5, 26) == 2);   // centrada: a célula menor já desce 2
    CHECK(menu_font_dy(MN_DT_BOTTOM, 9, 30, 5, 26) == 0);    // embaixo: a célula menor desce 4
    CHECK(menu_font_dy(MN_DT_TOP, 5, 26, 9, 30) == -4);      // a nova com o topo mais baixo: sobe
    CHECK(menu_font_dy(MN_DT_TOP, 8.6f, 30, 5, 26) == 4);    // arredonda
}
static void test_menu_fit_row(void) {          // linha de lista: a tinta (topo das maiúsculas até o pé do g) cabe na linha
    float dy, sc;
    menu_fit_row(66, 16, 76, &dy, &sc);           // tinta 60 em 66: centrada (3 acima), sem encolher
    CHECK(sc == 1.0f && fabsf(dy - (3 - 16)) < 1e-4f);
    menu_fit_row(54, 16, 76, &dy, &sc);           // tinta 60 em 54: encolhe para 0,9 e o topo encosta no da linha
    CHECK(fabsf(sc - 0.9f) < 1e-4f && fabsf(dy - (-16 * 0.9f)) < 1e-4f);
    menu_fit_row(0, 16, 76, &dy, &sc);            // sem altura: não mexe
    CHECK(sc == 1.0f && dy == 0);
}
static void test_menu_font_weight(void) {     // estreitada mais de 3%: negrito do Windows devolve a espessura do i, l e 1
    CHECK(menu_font_weight(1106, 1214) == 700);    // o caso medido no jogo (91%)
    CHECK(menu_font_weight(1000, 1020) == 400);    // quase igual: fica normal
    CHECK(menu_font_weight(1000, 1030) == 400 && menu_font_weight(1000, 1031) == 700);   // o limite: mais de 3%
    CHECK(menu_font_weight(1000, 900) == 400);     // mais estreita que a do jogo: nada a compensar
    CHECK(menu_font_weight(0, 900) == 400 && menu_font_weight(1000, 0) == 400);
}
static void test_menu_font_width(void) {      // Lilita One mais larga que a fonte do jogo: estreita até caber no mesmo espaço
    CHECK(menu_font_width(1000, 1200, 30) == 25);
    CHECK(menu_font_width(1000, 900, 30) == 0);    // mais estreita: fica a largura natural
    CHECK(menu_font_width(0, 900, 30) == 0 && menu_font_width(1000, 0, 30) == 0);
}
static void test_menu_find_middle_item(void) { // lista de 3 com o do meio escolhido: o passo vem também do amarelo
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -480, 360, 15, MN_WHITE);
    mn_line(g, &n, -320, 250, 10, MN_BLUE);
    mn_line(g, &n, -350, 160, 11, MN_YELLOW);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(t.ok && c.ok && fabsf(c.y0 - 110) < 0.5f);
}
static void test_menu_find_white_first_item(void) { // primeiro item branco (piscando) logo embaixo do título: o título fica
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -480, 360, 15, MN_WHITE);
    mn_line(g, &n, -350, 250, 11, MN_WHITE);
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    mn_line(g, &n, -480, 70, 15, MN_BLUE);
    mn_line(g, &n, -350, -20, 11, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(t.ok && fabsf(t.y0 - 310) < 0.5f);
}
static void test_menu_find_short_title(void) {  // título curto em cima de um primeiro item curto e itens largos embaixo
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -900, 360, 4, MN_WHITE);
    mn_line(g, &n, -100, 250, 3, MN_YELLOW);
    mn_line(g, &n, -1000, 160, 20, MN_BLUE);
    mn_line(g, &n, -1000, 70, 20, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(t.ok && c.ok);
}
static void test_menu_find_texture_order(void) {   // o jogo desenha as letras agrupadas por textura, não da esquerda
    MN_BOX y[24], g[200]; int ny = 0, n = 0; MN_RECT t, c;   // para a direita: linha longa chega em pedaços fora de ordem
    mn_line(y, &ny, -1000, 250, 24, MN_YELLOW);
    for (int i = 0; i < ny; i++) g[n++] = y[(i * 7) % ny];          // 7 e 24 primos entre si: todas, embaralhadas
    mn_line(g, &n, -1000, 160, 24, MN_BLUE);
    mn_line(g, &n, -1000, 70, 24, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(c.ok && fabsf(c.x0 + 1000) < 0.5f && fabsf(c.x1 - (-1000 + 23 * 64 + 60)) < 0.5f);
}
static void test_menu_find_dialog(void) {      // pergunta amarela em cima de uma fileira SIM NÃO CANCELAR: não é lista
    MN_BOX g[200]; int n = 0; MN_RECT t, c;           // de pé, então nada de cenoura (nem na pergunta, nem na fileira)
    mn_line(g, &n, -900, 250, 28, MN_YELLOW);
    mn_line(g, &n, -300, 160, 3, MN_BLUE);
    mn_line(g, &n, -60, 160, 3, MN_BLUE);
    mn_line(g, &n, 150, 160, 8, MN_YELLOW);
    menu_find(g, n, 1, &t, &c);
    CHECK(!c.ok && !t.ok);
}
static void test_menu_find_two_items(void) {   // lista de dois itens: o não escolhido é a única azul (revisão)
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -480, 360, 15, MN_WHITE);
    mn_line(g, &n, -350, 250, 11, MN_YELLOW);
    mn_line(g, &n, -320, 160, 10, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(t.ok && c.ok && c.y0 == 200);
}
static void test_menu_find_wide_middle(void) {  // três itens bem espaçados (passo 1,4 h), o do meio escolhido
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -320, 400, 10, MN_BLUE);
    mn_line(g, &n, -350, 260, 11, MN_YELLOW);
    mn_line(g, &n, -320, 120, 10, MN_BLUE);
    menu_find(g, n, 1, &t, &c);
    CHECK(c.ok && c.y0 == 210);
}
static void test_menu_find_message_row(void) {  // mensagem azul de duas linhas em cima de SIM NÃO com o NÃO amarelo
    MN_BOX g[200]; int n = 0; MN_RECT t, c;
    mn_line(g, &n, -900, 340, 25, MN_BLUE); mn_line(g, &n, -900, 250, 25, MN_BLUE);
    mn_line(g, &n, -300, 160, 3, MN_BLUE); mn_line(g, &n, 150, 160, 3, MN_YELLOW);
    menu_find(g, n, 1, &t, &c);
    CHECK(!c.ok);
}
static void test_menu_carrot_clear_bob(void) {  // a cenoura balança 0,05 h para a esquerda: a folga conta com isso
    MN_RECT c = { 1, -350, 200, 350, 300 }; float q[4]; menu_carrot_quad(&c, 1, 0, q);
    float Q = q[1] - q[0], vx0 = q[0] + 0.04f * Q, h = 100;
    MN_BOX g[2] = { { vx0 - 0.03f * h - 60, 210, vx0 - 0.03f * h, 310, MN_BLUE } };   // termina 3% de h antes da cenoura parada
    CHECK(!menu_carrot_clear(g, 1, &c, 1));
}
static void test_menu_carrot_clear(void) {     // a cenoura não pode encostar em letra de outra linha
    MN_BOX g[200]; int n = 0; MN_RECT c = { 1, -350, 200, 350, 300 };
    mn_line(g, &n, -350, 250, 11, MN_YELLOW);         // a própria linha
    mn_line(g, &n, -1000, 160, 20, MN_BLUE);          // linha de baixo mais larga, a um passo: não encosta
    CHECK(menu_carrot_clear(g, n, &c, 1));
    mn_line(g, &n, -520, 250, 2, MN_BLUE);            // letra no lugar da cenoura, na mesma altura
    CHECK(!menu_carrot_clear(g, n, &c, 1));
    MN_RECT off = { 0, -350, 200, 350, 300 };
    CHECK(!menu_carrot_clear(g, 0, &off, 1));
}
static void test_menu_ribbon_quad(void) {
    MN_RECT t = { 1, 400, 310, 1000, 410 }; float q[6];
    menu_ribbon_quad(&t, 1, q);              // q = x0, x1, ylo, yhi, x de s = 1/4 e de s = 3/4
    float Q = q[3] - q[2], k = Q / 128, inkc = 410 - 100 * 11 / 16.f;
    CHECK(fabsf((q[2] + q[3]) / 2 - inkc) < 0.5f);
    CHECK(q[0] + 40 * k <= 400 - 30 && q[1] - 40 * k >= 1000 + 30);                 // a faixa passa das letras
    CHECK(q[2] + Q * 32 / 128 <= 410 - 100 * 15 / 16.f && q[2] + Q * 104 / 128 >= 410 - 100 * 7 / 16.f);
    CHECK(fabsf(q[4] - (q[0] + 128 * k)) < 0.01f && fabsf(q[5] - (q[1] - 128 * k)) < 0.01f);
    menu_ribbon_quad(&t, 0, q);              // eixo y para baixo: tinta medida a partir de y0 (topo)
    CHECK(fabsf((q[2] + q[3]) / 2 - (310 + 100 * 11 / 16.f)) < 0.5f);
}
static void test_menu_carrot_quad(void) {
    MN_RECT c = { 1, -350, 200, 350, 300 }; float q[4];
    menu_carrot_quad(&c, 1, 0, q);
    float Q = q[1] - q[0];
    CHECK(fabsf(Q - (q[3] - q[2])) < 0.01f && Q > 100 && Q < 200);
    CHECK(q[0] + Q * 124 / 128 <= -350 - 15);
    CHECK(fabsf((q[2] + q[3]) / 2 - (300 - 100 * 11 / 16.f)) < 0.5f);
    float q2[4]; menu_carrot_quad(&c, 1, 0.5f, q2);
    CHECK(q2[0] < q[0] && q[0] - q2[0] < 10);                                         // vai e volta um pouco
}

static void test_power_parse(void) {         // p_<silhueta>.txt: linha do poder abaixo da vida (fração da silhueta)
    float dy = 0;
    CHECK(hud_power_parse("0.1929\n", &dy) && fabsf(dy - 0.1929f) < 1e-4f);
    CHECK(!hud_power_parse("", &dy) && !hud_power_parse("0", &dy) && !hud_power_parse("0.7", &dy) && !hud_power_parse("x", &dy));
}
static void test_power_slot_of(void) {         // peça do jogo (1º argumento da primitiva = nó + 8) -> barra do poder
    const unsigned NB = 0x0e93a578, NT = NB + 5 * 0x78;   // nós do poder (tabela 0x4d6140, posições 4 e 5)
    CHECK(hud_power_slot_of(NB + 8, NB, NT) == 1);         // Pernalonga
    CHECK(hud_power_slot_of(NT + 8, NB, NT) == 2);         // Taz
    CHECK(hud_power_slot_of(NB, NB, NT) == 0);             // sem o + 8 não é a peça
    CHECK(hud_power_slot_of(NB + 0x78 + 8, NB, NT) == 0);  // nó vizinho (a vida, a silhueta)
    CHECK(hud_power_slot_of(8, 0, 0) == 0);                // barra ainda não criada (nó 0)
}
static void test_power_visible(void) {           // largura mostrada da barra do poder (word +2 do registro do jogo)
    CHECK(!hud_power_visible(-1) && !hud_power_visible(0) && hud_power_visible(1) && hud_power_visible(80));
}
static void test_power_target(void) {         // largura alvo (unidades da base) a partir do valor do poder (0..240)
    CHECK(fabsf(hud_power_target(26, 80) - 80.0f / 3) < 1e-4f);    // parada: segue o valor, com fração
    CHECK(fabsf(hud_power_target(26, 79) - 79.0f / 3) < 1e-4f);
    CHECK(fabsf(hud_power_target(27, 79) - 79.0f / 3) < 1e-4f);    // o jogo ainda descendo 1 unidade: segue o valor
    CHECK(hud_power_target(10, 240) == 10);                        // enchendo (alvo 80, mostrada 10): fica a do jogo
    CHECK(hud_power_target(-1, 120) == 0 && hud_power_target(0, 0) == 0);   // não iniciada / vazia
    CHECK(hud_power_target(80, 255) == 80);                        // nunca passa da cheia
}
static void test_smooth(void) {               // aproximação exponencial no tempo (a barra anda contínua a 144 Hz)
    CHECK(hud_smooth(10, 20, 0, 0.1f) == 10);
    CHECK(hud_smooth(10, 20, -1, 0.1f) == 10);
    CHECK(fabsf(hud_smooth(10, 20, 0.1f, 0.1f) - (10 + 10 * (1 - expf(-1)))) < 1e-4f);
    CHECK(fabsf(hud_smooth(10, 20, 5, 0.1f) - 20) < 1e-3f);
    CHECK(hud_smooth(10, 20, 0.1f, 0) == 20);                      // sem suavização
}
static void test_power_outer_x(void) {        // ponta de fora do preenchimento para r unidades (o jogo desenha r - 1)
    CHECK(fabsf(hud_power_outer_x(100, 3.75f, 80, 0) - (100 + 79 * 3.75f)) < 1e-3f);   // Pernalonga: ancorada à esquerda
    CHECK(fabsf(hud_power_outer_x(100, 3.75f, 80, 1) - (100 - 79 * 3.75f)) < 1e-3f);   // Taz: ancorada à direita
    CHECK(hud_power_outer_x(100, 3.75f, 0.5f, 0) == 100);                               // menos de 1 unidade: largura 0
}
int main(void) {
    test_hud_kind();
    test_bmp_roundtrip();
    test_bmp_truncated();
    test_bmp_wrong_bpp();
    test_rgba_hash_differs();
    test_shadow_size_and_zero();
    test_shadow_spreads();
    test_shadow_sum();
    test_shadow_aniso();
    test_fonte_rewrite_on_brightness();
    test_fill_full_unchanged();
    test_fill_left_crop();
    test_fill_right_crop();
    test_fill_right_mirrored();
    test_fill_too_wide();
    test_medal_parse();
    test_widen();
    test_medal_quad();
    test_rgba_half();
    test_frame_from_medal();
    test_menu_color();
    test_kbd_merge();
    test_menu_class();
    test_menu_find_pause();
    test_menu_find_last_item();
    test_menu_find_none();
    test_menu_find_empty();
    test_menu_find_white_block();
    test_menu_find_hint_near_list();
    test_menu_find_white_item();
    test_menu_font_swap();
    test_menu_font_width();
    test_menu_font_weight();
    test_menu_font_dy();
    test_menu_fit_row();
    test_menu_find_middle_item();
    test_menu_find_white_first_item();
    test_menu_find_short_title();
    test_menu_find_texture_order();
    test_menu_find_dialog();
    test_menu_carrot_clear();
    test_menu_find_two_items(); test_menu_find_wide_middle(); test_menu_find_message_row(); test_menu_carrot_clear_bob();
    test_menu_ribbon_quad();
    test_menu_carrot_quad();
    test_power_parse(); test_power_slot_of(); test_power_target(); test_smooth(); test_power_outer_x();
    test_power_visible();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail ? 1 : 0;
}
