// Testes do menu principal 16:9 (src/menu16.c), rodam no Linux: bash build.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/menu16.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *INI =
    "; comentario\r\n[fundo]\r\nw=2730\r\nh=1536\r\ncentro=1365,802\r\n"
    "[item0]\r\nnome=1 jogador\r\nicone=195,665\r\nbrilho=157,627\r\nrotulo=168,948\r\nrotulo_hl=160,940\r\narea=190,665,600,1060\r\n"
    "[item1]\r\nnome=Configura\xe7\xe3o\r\nicone=1898,1083\r\nbrilho=1860,1045\r\nrotulo=1676,1272\r\nrotulo_hl=1676,1272\r\narea=1702,1083,2268,1398\r\n";

static void test_parse(void) {
    M16_LAYOUT L;
    CHECK(m16_parse(INI, &L) == 2);
    CHECK(L.w == 2730 && L.h == 1536);
    CHECK(!strcmp(L.it[0].name, "1 jogador") && L.it[0].icon_x == 195 && L.it[0].icon_y == 665);
    CHECK(L.it[0].hl_x == 160 && L.it[0].hl_y == 940 && L.it[0].glow_x == 157);
    CHECK(L.it[0].area.x0 == 190 && L.it[0].area.y1 == 1060);
    CHECK(!strcmp(L.it[1].name, "Configura\xe7\xe3o") && L.it[1].area.x1 == 2268);
    CHECK(m16_parse("[fundo]\nw=0\nh=10\n", &L) == 0);           // sem tamanho ou sem itens: inválido
    CHECK(m16_parse("[fundo]\nw=100\nh=50\n", &L) == 0);
}

static unsigned char *bmp_file(int w, int h, int bpp, long *size, const unsigned char *rows_bottom_up) {
    int stride = ((w * bpp / 8) + 3) & ~3; long n = 54 + (long)stride * h;
    unsigned char *f = calloc(1, (size_t)n);
    f[0] = 'B'; f[1] = 'M'; memcpy(f + 2, &n, 4); int off = 54; memcpy(f + 10, &off, 4);
    int hs = 40; memcpy(f + 14, &hs, 4); memcpy(f + 18, &w, 4); memcpy(f + 22, &h, 4);
    short pl = 1, bc = (short)bpp; memcpy(f + 26, &pl, 2); memcpy(f + 28, &bc, 2);
    for (int y = 0; y < h; y++) memcpy(f + 54 + (long)y * stride, rows_bottom_up + (long)y * w * (bpp / 8), (size_t)(w * bpp / 8));
    *size = n; return f;
}
static void test_bmp(void) {
    // 2x2, linha de baixo primeiro: (embaixo) azul, verde | (em cima) vermelho meio transparente, branco
    unsigned char rows[16] = { 255, 0, 0, 255,  0, 255, 0, 255,   0, 0, 128, 128,  255, 255, 255, 255 };
    long n; unsigned char *f = bmp_file(2, 2, 32, &n, rows);
    M16_IMG im = { 0 };
    CHECK(m16_bmp32(f, n, &im) && im.w == 2 && im.h == 2);
    CHECK(im.px[0] == 0 && im.px[2] == 128 && im.px[3] == 128);    // pixel (0,0) da imagem = o de cima à esquerda
    CHECK(im.px[8] == 255 && im.px[11] == 255);                     // (0,1): azul
    m16_free(&im); free(f);
    unsigned char r3[6] = { 1, 2, 3, 4, 5, 6 };
    f = bmp_file(2, 1, 24, &n, r3);
    CHECK(m16_bmp_any(f, n, &im) && im.w == 2 && im.h == 1 && im.px[0] == 1 && im.px[3] == 255 && im.px[4] == 4 && im.px[7] == 255);
    m16_free(&im); free(f);
    CHECK(!m16_bmp32((const unsigned char *)"XX", 2, &im));
}

static M16_IMG mk(int w, int h, unsigned char b, unsigned char g, unsigned char r, unsigned char a) {
    M16_IMG im = { w, h, malloc((size_t)w * h * 4) };
    for (int i = 0; i < w * h; i++) { im.px[i * 4] = b; im.px[i * 4 + 1] = g; im.px[i * 4 + 2] = r; im.px[i * 4 + 3] = a; }
    return im;
}
static void test_scale(void) {
    M16_IMG s = mk(4, 4, 0, 0, 0, 0);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 2; x++) { unsigned char *p = s.px + (y * 4 + x) * 4; p[0] = p[1] = p[2] = p[3] = 200; }
    M16_IMG d = { 2, 2, malloc(16) };
    m16_scale(&s, &d);                                     // metade: cada pixel é a média de 2x2
    CHECK(d.px[0] == 200 && d.px[3] == 200 && d.px[4] == 0 && d.px[7] == 0);
    M16_IMG d3 = { 3, 3, malloc(36) };
    m16_scale(&s, &d3);                                    // 4 -> 3: a coluna do meio pega metade de cada lado
    CHECK(d3.px[0] == 200 && abs(d3.px[4] - 100) <= 1 && d3.px[8] == 0);
    M16_IMG u = { 8, 8, malloc(256) };
    m16_scale(&s, &u);                                     // ampliação bilinear (4K): a borda vira uma rampa suave
    CHECK(u.px[0] == 200 && u.px[(0 * 8 + 7) * 4] == 0);  // as pontas ficam com a cor da borda
    CHECK(abs(u.px[(0 * 8 + 3) * 4] - 150) <= 1 && abs(u.px[(0 * 8 + 4) * 4] - 50) <= 1);
    CHECK(u.px[(5 * 8 + 3) * 4 + 3] == u.px[(0 * 8 + 3) * 4 + 3]);   // as linhas iguais continuam iguais
    m16_free(&s); m16_free(&d); m16_free(&d3); m16_free(&u);
}
static void test_over(void) {
    M16_IMG d = mk(4, 4, 100, 100, 100, 255), s = mk(2, 2, 50, 0, 0, 128);   // azul pré-multiplicado, alfa 1/2
    m16_over(&d, &s, 3, -1);                               // só o pixel (3,0) da destinação recebe
    CHECK(d.px[(0 * 4 + 3) * 4] == 50 + 100 * 127 / 255 && d.px[(0 * 4 + 3) * 4 + 1] == 100 * 127 / 255);
    CHECK(d.px[(1 * 4 + 3) * 4] == 100 && d.px[(0 * 4 + 2) * 4] == 100);
    m16_over(&d, &s, 10, 10);                              // fora: nada
    m16_over(&d, &s, -5, 0);
    CHECK(d.px[0] == 100);
    m16_free(&d); m16_free(&s);
}
static void test_fit_hit(void) {
    M16_LAYOUT L; m16_parse(INI, &L);
    M16_FIT f = m16_fit(2730, 1536, 2560, 1440);           // 16:9 na 16:9: escala só
    CHECK(f.ox == 0 && f.oy == 0 && f.s > 0.937 && f.s < 0.938);
    CHECK(m16_hit(&L, f, (int)(400 * f.s), (int)(1000 * f.s)) == 0);
    CHECK(m16_hit(&L, f, (int)(2000 * f.s), (int)(1200 * f.s)) == 1);
    CHECK(m16_hit(&L, f, 10, 10) == -1);
    int x, y; m16_center(&L, f, 0, &x, &y);
    CHECK(abs(x - (int)(395 * f.s)) <= 1 && abs(y - (int)(862.5 * f.s)) <= 1);
    M16_FIT g = m16_fit(2730, 1536, 1920, 1200);           // 16:10: faixas em cima e embaixo
    CHECK(g.ox == 0 && g.oy == (1200 - (int)(1536 * 1920.0 / 2730 + 0.5)) / 2);
    CHECK(m16_hit(&L, g, (int)(400 * g.s), g.oy + (int)(1000 * g.s)) == 0);
}

// o menu principal do jogo é reconhecido só quando os itens do pacote são os únicos clicáveis visíveis
static void test_match(void) {
    M16_LAYOUT L; m16_parse(INI, &L);                      // "1 jogador" e "Configuração"
    int map[M16_ITEMS];
    M16_GITEM menu[] = { { 3, 1, "titulo" }, { 4, 1, "Configura\xe7\xe3o" }, { 4, 1, "1 jogador" } };
    CHECK(m16_match(&L, menu, 3, map) == 1 && map[0] == 2 && map[1] == 1);   // ordem do jogo não importa; tipo 3 não clica
    M16_GITEM extra[] = { { 4, 1, "1 jogador" }, { 4, 1, "Configura\xe7\xe3o" }, { 1, 1, "Jogador 1" } };
    CHECK(m16_match(&L, extra, 3, map) == 0);             // outro item clicável visível: não é o menu principal
    M16_GITEM extra_oculto[] = { { 4, 1, "1 jogador" }, { 4, 1, "Configura\xe7\xe3o" }, { 4, 0, "Idioma" } };
    CHECK(m16_match(&L, extra_oculto, 3, map) == 1);      // item escondido pelo jogo não conta
    M16_GITEM oculto[] = { { 4, 0, "1 jogador" }, { 4, 1, "Configura\xe7\xe3o" } };
    CHECK(m16_match(&L, oculto, 2, map) == 0);            // item do pacote escondido no jogo
    M16_GITEM falta[] = { { 4, 1, "1 jogador" } };
    CHECK(m16_match(&L, falta, 1, map) == 0);
    M16_GITEM outro_tipo[] = { { 0, 1, "1 jogador" }, { 4, 1, "Configura\xe7\xe3o" } };
    CHECK(m16_match(&L, outro_tipo, 2, map) == 0);        // mesmo nome, mas texto clicável e não imagem
    M16_LAYOUT D = L; strcpy(D.it[1].name, "1 jogador");  // layout editado com nome repetido
    M16_GITEM um[] = { { 4, 1, "1 jogador" } };
    CHECK(m16_match(&D, um, 1, map) == 0);                // um item do jogo não serve a dois do pacote
    M16_GITEM dois[] = { { 4, 1, "1 jogador" }, { 4, 1, "1 jogador" } };
    CHECK(m16_match(&D, dois, 2, map) == 1 && map[0] != map[1]);
    CHECK(m16_match(&L, menu, 0, map) == 0 && m16_match(&L, NULL, 3, map) == 0);
}

static M16_LAYOUT pack_of(const char *const *names, int n) {
    M16_LAYOUT L; memset(&L, 0, sizeof L); L.w = 2688; L.h = 1512; L.n = n;
    for (int i = 0; i < n; i++) strcpy(L.it[i].name, names[i]);
    return L;
}
static void test_pick(void) {   // qual pacote vale para a tela: menu principal (0) ou Configuração (1)
    static const char *const principal[] = { "1 jogador", "2 jogadores", "Configura\xe7\xe3o", "Carregar Jogo", "Sair" };
    static const char *const config[] = { "Controles", "V\xed" "deo", "Som", "Voltar" };
    M16_LAYOUT P = pack_of(principal, 5), C = pack_of(config, 4);
    const M16_LAYOUT *packs[2] = { &P, &C };
    int map[M16_ITEMS];
    M16_GITEM menu1[] = { { 4, 1, "Controles" }, { 4, 1, "V\xed" "deo" }, { 4, 1, "Som" }, { 4, 0, "Idioma" }, { 4, 1, "Voltar" } };
    CHECK(m16_pick(packs, 2, menu1, 5, map) == 1 && map[0] == 0 && map[1] == 1 && map[2] == 2 && map[3] == 4);   // log de 26/11
    M16_GITEM menu0[] = { { 4, 1, "1 jogador" }, { 4, 1, "2 jogadores" }, { 4, 1, "Configura\xe7\xe3o" }, { 4, 1, "Carregar Jogo" }, { 4, 1, "Sair" } };
    CHECK(m16_pick(packs, 2, menu0, 5, map) == 0 && map[4] == 4);
    M16_GITEM idioma[] = { { 4, 1, "Controles" }, { 4, 1, "V\xed" "deo" }, { 4, 1, "Som" }, { 4, 1, "Idioma" }, { 4, 1, "Voltar" } };
    CHECK(m16_pick(packs, 2, idioma, 5, map) == -1);       // o Idioma aparecendo: desenho normal
    const M16_LAYOUT *so_config[2] = { NULL, &C };         // sem o pacote do menu principal
    CHECK(m16_pick(so_config, 2, menu1, 5, map) == 1 && m16_pick(so_config, 2, menu0, 5, map) == -1);
    CHECK(m16_pick(packs, 0, menu1, 5, map) == -1 && m16_pick(NULL, 2, menu1, 5, map) == -1);
}

static void test_tint(void) {                                   // letra branca vira a cor dada; o contorno escuro fica escuro
    unsigned char px[12] = { 255, 255, 255, 255,   128, 128, 128, 128,   20, 20, 20, 255 };
    M16_IMG im = { 3, 1, px };
    m16_tint(&im, 255, 218, 95);
    CHECK(px[0] == 95 && px[1] == 218 && px[2] == 255 && px[3] == 255);
    CHECK(px[4] == 48 && px[5] == 109 && px[6] == 128 && px[7] == 128);   // meio transparente: continua pré-multiplicado
    CHECK(px[8] == 7 && px[9] == 17 && px[10] == 20 && px[11] == 255);
}

int main(void) {
    test_parse(); test_bmp(); test_scale(); test_over(); test_tint(); test_fit_hit(); test_match(); test_pick();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
