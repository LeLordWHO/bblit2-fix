// Testes do contorno (Projeto A, etapa A3), rodam no Linux: bash build.sh
#include <stdio.h>
#include <string.h>
#include "../src/glrec.h"
#include "../src/toon.h"
#include "../src/glnames.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// lista de comandos montada à mão, como a gravação do mod
static GR_CMD L[64]; static int LN;
static void put(unsigned op, unsigned u0, unsigned u1, double a, double b, double c, double d, double e) {
    GR_CMD *k = &L[LN++]; memset(k, 0, sizeof *k);
    k->op = op; k->u[0] = u0; k->u[1] = u1;
    k->d[0] = a; k->d[1] = b; k->d[2] = c; k->d[3] = d; k->d[4] = e;
}
static void vtx(double x, double y, double z, int cls) { put(GR_VERTEX, 0, 0, x, y, z, 1, cls); }
static void tri(int cls, double z) { put(GR_BEGIN, 4, 0, 0, 0, 0, 0, 0); vtx(0, 0, z, cls); vtx(10, 0, z, cls); vtx(0, 10, z, cls); put(GR_END, 0, 0, 0, 0, 0, 0, 0); }
static TOON_TRI T[8];

static void test_collect_classes(void) {
    LN = 0; tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].obj == 0 && T[0].p[1][0] == 10 && T[0].p[2][2] == -1000);
    LN = 0; tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].obj == 1);
    LN = 0; tri(TOON_CLS_MESH3, -1000); tri(TOON_CLS_MESH4, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 2 && T[0].obj == 1 && T[1].obj == 1);
    LN = 0; put(GR_BEGIN, 4, 0, 0, 0, 0, 0, 0); vtx(0, 0, -1000, TOON_CLS_MESH2); vtx(1, 0, -1000, TOON_CLS_MESH1); vtx(0, 1, -1000, TOON_CLS_MESH2); put(GR_END, 0, 0, 0, 0, 0, 0, 0);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);                       // sombra redonda (0x464721): fora
    LN = 0; tri(TOON_CLS_SPRITE, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);
    LN = 0; tri(TOON_CLS_BLOCK, 0);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);                       // z = 0: sprite ou HUD
    LN = 0; tri(TOON_CLS_NONE, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);
    LN = 0; put(GR_BEGIN, 7 /* GL_QUADS */, 0, 0, 0, 0, 0, 0); vtx(0, 0, -1, 1); vtx(1, 0, -1, 1); vtx(1, 1, -1, 1); vtx(0, 1, -1, 1); put(GR_END, 0, 0, 0, 0, 0, 0, 0);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);
    CHECK(toon_is_object(TOON_CLS_MESH2) && toon_is_object(TOON_CLS_MESH4) && !toon_is_object(TOON_CLS_MESH1) && !toon_is_object(TOON_CLS_BLOCK));
}
static void test_collect_blend(void) {
    LN = 0; put(GR_ENABLE, 0x0BE2, 0, 0, 0, 0, 0, 0); put(GR_COLOR, 0, 0, 1, 1, 1, .5, 0); tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);                       // transparente (cachoeira, efeitos): fora
    LN = 0; put(GR_ENABLE, 0x0BE2, 0, 0, 0, 0, 0, 0); put(GR_ENABLE, 0x0BC0, 0, 0, 0, 0, 0, 0); put(GR_COLOR, 0, 0, 1, 1, 1, 1, 0); tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].cut == 1);      // recorte (folhas): entra com teste de alfa
    LN = 0; put(GR_COLOR, 0, 0, 1, 1, 1, .5, 0); tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].cut == 0);      // sem mistura, o alfa do vértice não importa
}
static void test_collect_lists(void) {   // por quadro: glClear(cor+prof.), lista principal, glClear só da profundidade, HUD
    LN = 0; put(GR_CLEAR, 0x4100, 0, 0, 0, 0, 0, 0); tri(TOON_CLS_BLOCK, -1000);
    put(GR_CLEAR, 0x0100, 0, 0, 0, 0, 0, 0); tri(TOON_CLS_MESH2, -500);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].obj == 0);      // o que vem depois do glClear do HUD fica fora
}
static void test_collect_translucent(void) {
    LN = 0; put(GR_ENABLE, 0x0BE2, 0, 0, 0, 0, 0, 0); put(GR_COLOR, 0, 0, 1, 1, 1, 1, 0); tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].cut == 1);      // mistura sem teste de alfa: o alfa da textura decide
    LN = 0; put(GR_ENABLE, 0x0BE2, 0, 0, 0, 0, 0, 0); put(GR_BLENDFUNC, 0x0302, 1, 0, 0, 0, 0, 0); tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 0);                       // aditivo (destino GL_ONE): brilho, fora
    LN = 0; put(GR_BLENDFUNC, 0x0302, 1, 0, 0, 0, 0, 0); tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].cut == 0);      // função aditiva sem mistura ligada: opaco
}
static void src_pos(void *u, int vi, float p[3]) { (void)u; (void)vi; p[0] = 1; p[1] = 2; p[2] = -3; }
static void test_collect_state(void) {
    LN = 0; put(GR_ENABLE, 0x0DE1, 0, 0, 0, 0, 0, 0); put(GR_BIND, 0x0DE1, 7, 0, 0, 0, 0, 0); tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].tex == 7);
    LN = 0; put(GR_BIND, 0x0DE1, 7, 0, 0, 0, 0, 0); put(GR_DISABLE, 0x0DE1, 0, 0, 0, 0, 0, 0); tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].tex == 0);
    LN = 0; put(GR_BEGIN, 4, 0, 0, 0, 0, 0, 0); put(GR_TEXCOORD, 0, 0, 2, 4, 0, 2, 0);
    vtx(0, 0, -5, TOON_CLS_BLOCK); vtx(1, 0, -5, TOON_CLS_BLOCK); vtx(0, 1, -5, TOON_CLS_BLOCK); put(GR_END, 0, 0, 0, 0, 0, 0, 0);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].tc[0][0] == 2 && T[0].tc[0][1] == 4 && T[0].tc[0][2] == 2);
    TOON_SRC s = { src_pos, NULL, NULL };
    LN = 0; tri(TOON_CLS_MESH2, -1000);
    CHECK(toon_collect(L, LN, &s, T, 8) == 1 && T[0].p[0][0] == 1 && T[0].p[0][1] == 2 && T[0].p[0][2] == -3);
}
static void test_collect_viewports(void) {
    LN = 0;
    put(GR_VIEWPORT, 0, 0, 0, 0, 640, 480, 0);                          // índice 0
    put(GR_ORTHO, 0, 0, -320, 320, -240, 240, 0);                       // índice 1
    tri(TOON_CLS_BLOCK, -1000);                                         // índices 2..6
    put(GR_VIEWPORT, 0, 0, 0, 240, 640, 240, 0);                        // índice 7: tela dividida
    tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 2 && T[0].vp == 0 && T[1].vp == 7 && T[0].ortho == 1 && T[1].ortho == 1);
    LN = 0; tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 8) == 1 && T[0].vp == -1 && T[0].ortho == -1);
}
static void test_collect_cap(void) {
    LN = 0; tri(TOON_CLS_BLOCK, -1000); tri(TOON_CLS_BLOCK, -1000);
    CHECK(toon_collect(L, LN, NULL, T, 1) == 1);
}
// grade 9x9: objeto (máscara 1) a 1000 nas colunas 0..4, resto definido por caso
static unsigned char M[81]; static float D[81];
static void grid(float right_dist, int right_obj) {
    for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) {
        int o = x <= 4; M[y * 9 + x] = (unsigned char)(o ? 1 : right_obj); D[y * 9 + x] = o ? 1000 : right_dist;
    }
}
static void test_edge(void) {
    grid(3000, 0);
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, NULL) == 1);                     // borda do objeto com cenário atrás
    CHECK(toon_edge_ref(M, D, 9, 9, 2, 4, 2, NULL) == 0);                     // meio do objeto
    CHECK(toon_edge_ref(M, D, 9, 9, 5, 4, 2, NULL) == 0);                     // cenário: o traço fica do lado do objeto
    grid(1100, 1);
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, NULL) == 1);                     // braço na frente do corpo (10%)
    grid(1010, 1);
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, NULL) == 0);                     // superfície contínua (junta)
    grid(TOON_FAR, 0);
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, NULL) == 1);                     // nada atrás (céu)
    grid(900, 0);
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, NULL) == 0);                     // cenário na frente do objeto
    grid(1000, 1);
    CHECK(toon_edge_ref(M, D, 9, 9, 0, 4, 2, NULL) == 0);               // fora da imagem não conta: sem traço na borda da tela
    grid(3000, 0);
    static const int left[4] = { 0, 0, 5, 9 };                          // tela dividida: viewport da esquerda (x < 5)
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, left) == 0);               // o vizinho da outra viewport não conta
    static const int all[4] = { 0, 0, 9, 9 };
    CHECK(toon_edge_ref(M, D, 9, 9, 4, 4, 2, all) == 1);
}
static void test_radius(void) {
    CHECK(toon_radius(2, 2) == 4);
    CHECK(toon_radius(9, 1) == 6);
    CHECK(toon_radius(0, 2) == 2);
}
static int overlap(unsigned a, unsigned an, unsigned b, unsigned bn) { return a < b + bn && b < a + an; }
static void test_gl_names(void) {   // nomes fixos do mod: faixas sem sobreposição (a do contorno já caiu em cima das sombras do HUD)
    CHECK(!overlap(GLN_FX_BASE, GLN_FX_N, GLN_TOON_BASE, GLN_TOON_N));
    CHECK(!overlap(GLN_FX_BASE, GLN_FX_N, GLN_SHADOW_BASE, GLN_SHADOW_N));
    CHECK(!overlap(GLN_TOON_BASE, GLN_TOON_N, GLN_SHADOW_BASE, GLN_SHADOW_N));
}
int main(void) {
    test_collect_classes(); test_collect_blend(); test_collect_state(); test_collect_viewports(); test_collect_cap(); test_collect_lists(); test_collect_translucent();
    test_edge(); test_radius(); test_gl_names();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
