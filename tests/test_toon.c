// Testes do contorno (Projeto A, etapa A3), rodam no Linux: bash build.sh
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/glrec.h"
#include "../src/toon.h"
#include "../src/glnames.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// lista de comandos montada à mão, como a gravação do mod
static GR_CMD L[2048]; static int LN;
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
    CHECK(!overlap(GLN_MEDAL_BASE, GLN_MEDAL_N, GLN_FX_BASE, GLN_FX_N));
    CHECK(!overlap(GLN_MEDAL_BASE, GLN_MEDAL_N, GLN_TOON_BASE, GLN_TOON_N));
    CHECK(!overlap(GLN_MEDAL_BASE, GLN_MEDAL_N, GLN_SHADOW_BASE, GLN_SHADOW_N));
    CHECK(!overlap(GLN_MENU_BASE, GLN_MENU_N, GLN_FX_BASE, GLN_FX_N));
    CHECK(!overlap(GLN_MENU_BASE, GLN_MENU_N, GLN_TOON_BASE, GLN_TOON_N));
    CHECK(!overlap(GLN_MENU_BASE, GLN_MENU_N, GLN_MEDAL_BASE, GLN_MEDAL_N));
    CHECK(!overlap(GLN_MENU_BASE, GLN_MENU_N, GLN_SHADOW_BASE, GLN_SHADOW_N));
    CHECK(!overlap(GLN_POWER_BASE, GLN_POWER_N, GLN_FX_BASE, GLN_FX_N));          // barra do poder (0.15.1)
    CHECK(!overlap(GLN_POWER_BASE, GLN_POWER_N, GLN_TOON_BASE, GLN_TOON_N));
    CHECK(!overlap(GLN_POWER_BASE, GLN_POWER_N, GLN_MEDAL_BASE, GLN_MEDAL_N));
    CHECK(!overlap(GLN_POWER_BASE, GLN_POWER_N, GLN_MENU_BASE, GLN_MENU_N));
    CHECK(!overlap(GLN_POWER_BASE, GLN_POWER_N, GLN_VA_BASE, GLN_VA_N));
    CHECK(!overlap(GLN_POWER_BASE, GLN_POWER_N, GLN_SHADOW_BASE, GLN_SHADOW_N));
    CHECK(!overlap(GLN_VA_BASE, GLN_VA_N, GLN_FX_BASE, GLN_FX_N) && !overlap(GLN_VA_BASE, GLN_VA_N, GLN_TOON_BASE, GLN_TOON_N) &&
          !overlap(GLN_VA_BASE, GLN_VA_N, GLN_MEDAL_BASE, GLN_MEDAL_N) && !overlap(GLN_VA_BASE, GLN_VA_N, GLN_MENU_BASE, GLN_MENU_N) &&
          !overlap(GLN_VA_BASE, GLN_VA_N, GLN_SHADOW_BASE, GLN_SHADOW_N));
}

// ---------------------------------------------------------------- volume (etapa A4)
#define KK 1000.0f
static float NR[2048][3];
static TOON_NWORK NW;
static float len3(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static int near3(const float *v, float x, float y, float z, float tol) { return fabsf(v[0] - x) < tol && fabsf(v[1] - y) < tol && fabsf(v[2] - z) < tol; }
static int zero3(const float *v) { return v[0] == 0 && v[1] == 0 && v[2] == 0; }
// ponto dado no espaço de vista, gravado como o pool do jogo: (X, Y) de tela = vista·K/D, z de vista; u = ponteiro, nó, chave
static void vp(unsigned ptr, float x, float y, float z, int cls) {
    double D = z >= 0 ? z + 1 : -z;
    put(GR_VERTEX, ptr, 0x1000, x * KK / D, y * KK / D, z, 1, cls); L[LN - 1].u[2] = ptr;
}
static void begin_tris(void) { put(GR_BEGIN, 4, 0, 0, 0, 0, 0, 0); }
static void end_tris(void) { put(GR_END, 0, 0, 0, 0, 0, 0, 0); }

static void test_view(void) {
    float o[3]; toon_view(10, 20, -100, 50, o);
    CHECK(near3(o, 20, 40, -100, 1e-4f));
    toon_view(10, 20, 3, 50, o);                         // z ≥ 0: D = z + 1
    CHECK(near3(o, 0.8f, 1.6f, 3, 1e-4f));
}
static void test_shade(void) {
    const float *n = toon_light_side, m[3] = { -n[0], -n[1], -n[2] };
    const float c[3] = { 0.8f, 0.5f, 0.2f }; float o[3];
    CHECK(fabsf(len3(toon_light_side) - 1) < 1e-4f);
    toon_shade(c, n, n, toon_light_side, 0.4f, 0.3f, o);
    CHECK(near3(o, 0.8f, 0.5f, 0.2f, 1e-4f));            // de frente para a luz e para a câmera: igual
    toon_shade(c, m, n, toon_light_side, 1, 0, o);
    CHECK(near3(o, 0.24f, 0.15f, 0.06f, 1e-4f));         // de costas para a luz, volume 1: 30% da cor
    const float right[3] = { 1, 0, 0 }, left[3] = { -1, 0, 0 }, v[3] = { 0, 0, 1 };
    toon_shade(c, right, v, toon_light_side, 0, 0, o);
    CHECK(near3(o, 0.8f, 0.5f, 0.2f, 1e-6f));            // tudo em 0: identidade
    toon_shade(c, right, v, toon_light_side, 0, 1, o);
    CHECK(o[0] > 0.8f && o[1] > 0.5f && o[2] > 0.2f && o[0] <= 1 && o[1] <= 1 && o[2] <= 1);   // de lado: brilho na borda
    const float w[3] = { 1, 1, 1 };
    toon_shade(w, right, v, toon_light_side, 0, 1, o);
    CHECK(near3(o, 1, 1, 1, 1e-6f));                     // nunca passa de 1
    // o brilho da borda fica do lado da sombra: na borda virada para a luz ele some, na de trás ele é inteiro
    float lit[3], dark[3];
    toon_shade(c, left, v, toon_light_side, 0, 1, lit);
    toon_shade(c, right, v, toon_light_side, 0, 1, dark);
    CHECK(lit[0] < 0.8f + 0.02f && dark[0] > 0.8f + 0.09f);
    // luz de lado: a metade do personagem virada para longe da luz fica bem mais escura que a de frente para a câmera
    float front[3], away[3];
    toon_shade(w, v, v, toon_light_side, 0.4f, 0, front);
    toon_shade(w, right, v, toon_light_side, 0.4f, 0, away);
    CHECK(front[0] > 0.9f && away[0] < 0.8f);
}
static void test_normals_facing(void) {
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 3);
    CHECK(near3(NR[1], 0, 0, 1, 1e-4f) && near3(NR[2], 0, 0, 1, 1e-4f) && near3(NR[3], 0, 0, 1, 1e-4f));
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 3);  // sentido trocado: peça aberta, orientada para a câmera
    CHECK(near3(NR[1], 0, 0, 1, 1e-4f) && near3(NR[3], 0, 0, 1, 1e-4f));
    CHECK(zero3(NR[0]) && zero3(NR[4]));                 // glBegin/glEnd: sem normal
}
static void test_normals_shared(void) {   // dois triângulos com a aresta B-C em comum: um de frente, outro inclinado
    LN = 0; begin_tris();
    vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2);
    vp(0x20, 100, 0, -1000, TOON_CLS_MESH3); vp(0x40, 100, 100, -900, TOON_CLS_MESH3); vp(0x30, 0, 100, -1000, TOON_CLS_MESH3);
    end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 6);
    // face 2: (D - B) x (C - B) = (0,100,100) x (-100,100,0) = (-10000,-10000,10000), já para a câmera; peso = área
    float f2[3] = { -10000, -10000, 10000 }, s[3] = { f2[0], f2[1], f2[2] + 10000 }, ls = len3(s), l2 = len3(f2);
    CHECK(near3(NR[1], 0, 0, 1, 1e-4f));                 // ponto só do primeiro
    CHECK(near3(NR[2], s[0] / ls, s[1] / ls, s[2] / ls, 1e-3f) && near3(NR[3], s[0] / ls, s[1] / ls, s[2] / ls, 1e-3f));
    CHECK(near3(NR[6], s[0] / ls, s[1] / ls, s[2] / ls, 1e-3f));
    CHECK(near3(NR[5], f2[0] / l2, f2[1] / l2, f2[2] / l2, 1e-3f));   // ponto só do segundo
}
// octaedro fechado de raio 100 em (0, 0, -1000); rev: máscara de faces com o sentido trocado
static void octa_skip(unsigned base, unsigned rev, unsigned skip);
static void octa(unsigned base, unsigned rev) { octa_skip(base, rev, 0); }
static void octa_skip(unsigned base, unsigned rev, unsigned skip) {
    static const float P[6][3] = { { 100, 0, 0 }, { -100, 0, 0 }, { 0, 100, 0 }, { 0, -100, 0 }, { 0, 0, 100 }, { 0, 0, -100 } };
    begin_tris();
    for (int f = 0; f < 8; f++) {
        int ix[3] = { f & 1 ? 1 : 0, f & 2 ? 3 : 2, f & 4 ? 5 : 4 };
        const float *a = P[ix[0]], *b = P[ix[1]], *c = P[ix[2]];
        float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, w[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
        float nx = u[1] * w[2] - u[2] * w[1], ny = u[2] * w[0] - u[0] * w[2], nz = u[0] * w[1] - u[1] * w[0];
        int out = nx * (a[0] + b[0] + c[0]) + ny * (a[1] + b[1] + c[1]) + nz * (a[2] + b[2] + c[2]) > 0;
        if (out == !!(rev >> f & 1)) { int t = ix[1]; ix[1] = ix[2]; ix[2] = t; }   // para fora, ou trocado na máscara
        if (skip >> f & 1) continue;                                                 // face que o jogo não mandou
        for (int k = 0; k < 3; k++) vp(base + 16 * (unsigned)ix[k], P[ix[k]][0], P[ix[k]][1], P[ix[k]][2] - 1000, TOON_CLS_MESH2);
    }
    end_tris();
}
// a normal do ponto (100, 0, -1000) do primeiro octaedro (comando 1 + 3·face + vértice)
static const float *octa_px(void) { for (int i = 0; i < LN; i++) if (L[i].op == GR_VERTEX && L[i].u[0] == 0x100) return NR[i]; return NULL; }
static const float *octa_pz(unsigned ptr) { for (int i = 0; i < LN; i++) if (L[i].op == GR_VERTEX && L[i].u[0] == ptr) return NR[i]; return NULL; }
static void test_normals_closed(void) {
    // o ponto (100, 0, -1000) fica no contorno (ligeiramente de costas para a câmera): a normal tem que ser (1, 0, 0),
    // para fora, e não puxada para a câmera pelas faces de trás viradas
    LN = 0; octa(0x100, 0);
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 24);
    CHECK(near3(octa_px(), 1, 0, 0, 1e-3f));
    CHECK(near3(octa_pz(0x100 + 16 * 4), 0, 0, 1, 1e-3f));
    // o ponto de trás (0, 0, -1100) só aparece em faces de costas: cada canto recebe a normal do lado que a câmera
    // veria (dentro da peça), não a de fora
    CHECK(near3(octa_pz(0x100 + 16 * 5), 0, 0, 1, 1e-3f));
    LN = 0; octa(0x100, 0x5A);                           // 4 faces com o sentido trocado (como os ~20% do jogo)
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 24 && near3(octa_px(), 1, 0, 0, 1e-3f));
    LN = 0; octa(0x100, 0xFF);                           // todas para dentro
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 24 && near3(octa_px(), 1, 0, 0, 1e-3f));
    LN = 0; octa(0x100, 0); octa(0x800, 0xFF);           // duas peças no mesmo quadro: cada uma decide sozinha
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 48 && near3(octa_px(), 1, 0, 0, 1e-3f) && near3(octa_pz(0x800), 1, 0, 0, 1e-3f));
}

// todo canto com normal fica do lado da face que a câmera vê (a face, virada para a câmera, e a normal concordam)
static int corners_face_camera(void) {
    int bad = 0, tri = 0, c[3];
    for (int i = 0; i < LN; i++) {
        if (L[i].op != GR_VERTEX) continue;
        c[tri++] = i;
        if (tri < 3) continue;
        tri = 0;
        float p[3][3];
        for (int k = 0; k < 3; k++) toon_view((float)L[c[k]].d[0], (float)L[c[k]].d[1], (float)L[c[k]].d[2], KK, p[k]);
        float a[3] = { p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2] }, b[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] };
        float N[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        float cc[3] = { (p[0][0] + p[1][0] + p[2][0]) / 3, (p[0][1] + p[1][1] + p[2][1]) / 3, (p[0][2] + p[1][2] + p[2][2]) / 3 };
        if (-(N[0] * cc[0] + N[1] * cc[1] + N[2] * cc[2]) < 0) { N[0] = -N[0]; N[1] = -N[1]; N[2] = -N[2]; }
        for (int k = 0; k < 3; k++) if (!zero3(NR[c[k]]) && N[0] * NR[c[k]][0] + N[1] * NR[c[k]][1] + N[2] * NR[c[k]][2] <= 0) bad++;
    }
    return bad;
}
// tigela de raio 100 em (0, 0, -1000), aberta para a câmera: rings anéis de 12 pontos, fundo em (0, 0, -1100);
// flip: máscara (por número da face, módulo 32) de faces com o sentido trocado
static int bowl(int rings, unsigned flip) {
    LN = 0; begin_tris();
    int nf = 0;
    for (int r = 0; r < rings; r++)
        for (int k = 0; k < 12; k++) {
            float t0 = 1.5707963f * r / rings, t1 = 1.5707963f * (r + 1) / rings, f0 = 0.5235988f * k, f1 = 0.5235988f * (k + 1);
            float P[4][3] = { { 100 * sinf(t0) * cosf(f0), 100 * sinf(t0) * sinf(f0), -1000 - 100 * cosf(t0) },
                              { 100 * sinf(t1) * cosf(f0), 100 * sinf(t1) * sinf(f0), -1000 - 100 * cosf(t1) },
                              { 100 * sinf(t1) * cosf(f1), 100 * sinf(t1) * sinf(f1), -1000 - 100 * cosf(t1) },
                              { 100 * sinf(t0) * cosf(f1), 100 * sinf(t0) * sinf(f1), -1000 - 100 * cosf(t0) } };
            unsigned id[4] = { r ? (unsigned)(r * 12 + k) : 999u, (unsigned)((r + 1) * 12 + k), (unsigned)((r + 1) * 12 + (k + 1) % 12), r ? (unsigned)(r * 12 + (k + 1) % 12) : 999u };
            static const int Q[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
            for (int q = r ? 0 : 0; q < (r ? 2 : 1); q++, nf++) {
                int o[3] = { Q[q][0], Q[q][1], Q[q][2] };
                if (flip >> (nf & 31) & 1) { int t = o[1]; o[1] = o[2]; o[2] = t; }
                for (int j = 0; j < 3; j++) vp(0x10000 + 16 * id[o[j]], P[o[j]][0], P[o[j]][1], P[o[j]][2], TOON_CLS_MESH2);
            }
        }
    end_tris();
    return nf;
}
static void test_normals_bowl(void) {   // peça aberta vista por dentro (balde, barril, cano): luz do lado de dentro
    int nf = bowl(4, 0);
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == nf * 3);
    CHECK(corners_face_camera() == 0);
    CHECK(near3(octa_pz(0x10000 + 16 * 999), 0, 0, 1, 1e-2f));      // fundo: para a câmera
    nf = bowl(4, 0x00A5C3u);                                          // com faces trocadas: igual
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == nf * 3 && corners_face_camera() == 0);
    CHECK(near3(octa_pz(0x10000 + 16 * 999), 0, 0, 1, 1e-2f));
}
// cano de 8 lados ao longo de x, raio 50, centro (0, 0, -1000), segs segmentos de 20; o teste olha o ponto do
// primeiro anel em 45° (de frente para a câmera)
static void tube(int segs) {
    LN = 0; begin_tris();
    for (int sgi = 0; sgi < segs; sgi++)
        for (int k = 0; k < 8; k++) {
            float x0 = -60 + 20.0f * sgi, x1 = x0 + 20, f0 = 0.7853982f * k, f1 = 0.7853982f * (k + 1);
            float P[4][3] = { { x0, 50 * sinf(f0), -1000 + 50 * cosf(f0) }, { x1, 50 * sinf(f0), -1000 + 50 * cosf(f0) },
                              { x1, 50 * sinf(f1), -1000 + 50 * cosf(f1) }, { x0, 50 * sinf(f1), -1000 + 50 * cosf(f1) } };
            unsigned id[4] = { (unsigned)(sgi * 8 + k), (unsigned)((sgi + 1) * 8 + k), (unsigned)((sgi + 1) * 8 + (k + 1) % 8), (unsigned)(sgi * 8 + (k + 1) % 8) };
            static const int Q[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
            for (int q = 0; q < 2; q++) for (int j = 0; j < 3; j++) vp(0x20000 + 16 * id[Q[q][j]], P[Q[q][j]][0], P[Q[q][j]][1], P[Q[q][j]][2], TOON_CLS_MESH2);
        }
    end_tris();
}
static void test_normals_tube(void) {   // a regra não depende de quantos segmentos a peça tem
    float a[3], b[3];
    tube(1); CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) > 0); memcpy(a, octa_pz(0x20000 + 16 * 1), sizeof a);
    tube(7); CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) > 0); memcpy(b, octa_pz(0x20000 + 16 * 1), sizeof b);
    // igual com 1 e com 7 segmentos; radial (x = 0) e entre as faces vizinhas (45° a 67,5°, pelo peso de área)
    CHECK(near3(a, b[0], b[1], b[2], 1e-4f) && fabsf(a[0]) < 1e-4f && a[1] > 0.7071f && a[1] < 0.9239f && a[2] > 0.3827f);
    CHECK(corners_face_camera() == 0);
}
static void test_normals_missing(void) {   // peça fechada com faces que não vieram: o contorno continua de lado
    LN = 0; octa_skip(0x100, 0, 0x80);                                // 1 de 8 faces faltando (14% das arestas soltas)
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 21 && near3(octa_px(), 1, 0, 0, 1e-3f));
    LN = 0; octa_skip(0x100, 0x5A, 0x88);                             // 2 faltando, 4 trocadas
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 18 && near3(octa_px(), 1, 0, 0, 1e-3f) && corners_face_camera() == 0);
}
static void test_normals_load(void) {   // mapa de pontos nunca passa de 3/4: sem varredura do mapa inteiro a cada ponto novo
    TOON_NWORK w; CHECK(toon_nwork_init(&w, 16, 64));
    LN = 0; begin_tris();
    for (int t = 0; t < 40; t++) for (int k = 0; k < 3; k++) vp(0x40000 + 16 * (unsigned)(t * 3 + k), (float)(k == 1) * 50 + t, (float)(k == 2) * 50, -1000, TOON_CLS_MESH2);
    end_tris();
    int got = toon_normals(L, LN, NULL, KK, NR, &w);
    CHECK(got == 12 && w.pused <= 12);                                // 16 · 3/4 = 12 pontos: 4 triângulos
    toon_nwork_free(&w);
}
static void test_normals_lonely(void) {
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_BLOCK); vp(0x20, 100, 0, -1000, TOON_CLS_BLOCK); vp(0x30, 0, 100, -1000, TOON_CLS_BLOCK); end_tris();
    vp(0x40, 0, 0, -1000, TOON_CLS_MESH2);              // ponto de objeto fora de triângulo
    for (int i = 0; i < LN; i++) NR[i][0] = 7;            // lixo de antes: tem que ser zerado
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);
    int z = 1; for (int i = 0; i < LN; i++) z &= zero3(NR[i]);
    CHECK(z);
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH1); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);   // sombra redonda no meio: fora
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); vp(0x30, 200, 0, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);   // triângulo sem área: sem normal (nunca preto)
}
static void test_normals_behind(void) {
    LN = 0; begin_tris(); vp(0x10, 0, 0, 0, TOON_CLS_MESH2); vp(0x20, 100, 0, 0, TOON_CLS_MESH2); vp(0x30, 0, 100, 0, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);
}
static void test_normals_hud(void) {
    LN = 0; put(GR_CLEAR, 0x0100, 0, 0, 0, 0, 0, 0);
    begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);   // ícones 3D do HUD (cenoura, moeda): sem volume
}
static void test_normals_translucent(void) {
    LN = 0; put(GR_ENABLE, 0x0BE2, 0, 0, 0, 0, 0, 0); put(GR_BLENDFUNC, 0x0302, 1 /* GL_ONE */, 0, 0, 0, 0, 0);
    begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); end_tris();
    CHECK(toon_normals(L, LN, NULL, KK, NR, &NW) == 0);   // brilho aditivo: fica como o jogo manda
}
// posição do quadro intermediário vinda de fora: o triângulo de frente vira um plano de lado (x = -500)
static void side_pos(void *u, int i, float p[3]) {
    (void)u; static const float Y[] = { 0, 0, 100 }, Z[] = { -1000, -1100, -1000 };
    int k = (int)L[i].u[0] / 16 - 1; double D = -Z[k];
    p[0] = (float)(-500 * KK / D); p[1] = (float)(Y[k] * KK / D); p[2] = Z[k];
}
static void test_normals_src(void) {
    LN = 0; begin_tris(); vp(0x10, 0, 0, -1000, TOON_CLS_MESH2); vp(0x20, 100, 0, -1000, TOON_CLS_MESH2); vp(0x30, 0, 100, -1000, TOON_CLS_MESH2); end_tris();
    TOON_SRC s = { side_pos, NULL, NULL };
    CHECK(toon_normals(L, LN, &s, KK, NR, &NW) == 3);
    CHECK(near3(NR[1], 1, 0, 0, 1e-3f) && near3(NR[2], 1, 0, 0, 1e-3f));   // para o lado da câmera (x > -500)
}
static void test_normals_cap(void) {   // espaço de trabalho pequeno: o que não couber fica sem normal, sem estourar
    TOON_NWORK w; CHECK(toon_nwork_init(&w, 4, 2));
    LN = 0; octa(0x100, 0);
    int got = toon_normals(L, LN, NULL, KK, NR, &w);
    CHECK(got >= 0 && got <= 6);
    toon_nwork_free(&w);
}

// ---------------------------------------------------------------- sombras de contato (etapa A5)
#define AG 64
static float AD[AG * AG];
static const TOON_CAM CAMF = { 0, 0, AG, AG, -32, 32, -32, 32, 640, 65536 };   // um pixel = 1,56 unidade a D = 1000
static void ad_fill(float (*D)(int x, int y)) { for (int y = 0; y < AG; y++) for (int x = 0; x < AG; x++) { float d = D(x, y); AD[y * AG + x] = d < 0 ? 1.0f : d / 65536.0f; } }
static float ao(int x, int y, const TOON_CAM *c) { return toon_ao_ref(AD, AG, AG, x, y, c, 60, 0); }
static void test_cam_view(void) {
    float o[3];
    toon_cam_view(&CAMF, 32, 32, 1000 / 65536.0f, o);
    CHECK(near3(o, 0, 0, -1000, 1e-2f));
    toon_cam_view(&CAMF, 64, 32, 1000 / 65536.0f, o);
    CHECK(near3(o, 50, 0, -1000, 1e-2f));
    TOON_CAM c2 = CAMF; c2.vx = 64;
    toon_cam_view(&c2, 128, 32, 1000 / 65536.0f, o);
    CHECK(near3(o, 50, 0, -1000, 1e-2f));                // viewport deslocada: mesmo ponto
}
static void test_ao_radius(void) {
    CHECK(fabsf(toon_ao_radius_px(&CAMF, 60, 1000) - 38.4f) < 1e-3f);
    CHECK(fabsf(toon_ao_radius_px(&CAMF, 60, 2000) - 19.2f) < 1e-3f);
    CHECK(toon_ao_radius_px(&CAMF, 60, 40000) == 1.5f && toon_ao_radius_px(&CAMF, 60, 500) == 48.0f);
}
static float d_flat(int x, int y) { (void)x; (void)y; return 1000; }
static float d_slope(int x, int y) { (void)x; return 1000 + 4.0f * (32 - y); }
static float d_concave(int x, int y) { (void)x; return y >= 32 ? 1000 : 1000 - 4.0f * (32 - y); }   // chão vindo para a câmera até a parede
static float d_convex(int x, int y) { (void)x; return y >= 32 ? 1000 : 1000 + 4.0f * (32 - y); }
static float d_halo(int x, int y) { return x >= 24 && x < 40 && y >= 24 && y < 40 ? 400 : 3000; }
static float d_sky(int x, int y) { return y >= 48 ? -1 : d_concave(x, y); }
static float d_split(int x, int y) { (void)y; return x < 32 ? 1000 : 1000 - 4.0f * (x - 31); }   // parede só na metade direita
static void test_ao_flat(void) { ad_fill(d_flat); CHECK(ao(32, 32, &CAMF) < 0.02f); ad_fill(d_slope); CHECK(ao(32, 32, &CAMF) < 0.02f); }
static void test_ao_corner(void) {
    ad_fill(d_concave); float a = ao(32, 33, &CAMF);
    CHECK(a > 0.15f && a <= 1);                           // canto entre chão e parede (escurece o chão junto da parede)
    ad_fill(d_convex); CHECK(ao(32, 30, &CAMF) < 0.02f);  // quina para fora
}
static void test_ao_halo(void) { ad_fill(d_halo); CHECK(ao(40, 32, &CAMF) < 0.02f && ao(23, 32, &CAMF) < 0.02f); }
static void test_ao_sky(void) {
    ad_fill(d_sky); CHECK(ao(32, 50, &CAMF) == 0);
    float a = ao(32, 30, &CAMF); CHECK(a >= 0 && a <= 1);
}
static void test_ao_viewport(void) {
    ad_fill(d_split);
    CHECK(ao(30, 32, &CAMF) > 0.15f);                      // a tela inteira vê a parede da direita
    TOON_CAM left = { 0, 0, 32, AG, -16, 16, -32, 32, 640, 65536 };
    CHECK(ao(30, 32, &left) < 0.02f);                      // tela dividida: a outra viewport não conta
}

// testes pedidos na revisão: prendem as regras da referência que o shader copia
static void test_cam_view_y(void) {
    TOON_CAM c = { 0, 10, 64, 32, -32, 32, -8, 24, 640, 65536 };   // viewport em y = 10, mais baixa que larga, glOrtho assimétrico
    float o[3]; toon_cam_view(&c, 32, 26, 1000 / 65536.0f, o);
    CHECK(near3(o, 0, 12.5f, -1000, 1e-2f));               // sy = -8 + (26 - 10)/32·32 = 8 → 8·1000/640
}
static void test_ao_radius_scale(void) {
    TOON_CAM c = { 0, 0, 128, 64, -32, 32, -16, 16, 640, 65536 };   // 2 pixels por unidade do glOrtho
    CHECK(fabsf(toon_ao_radius_px(&c, 60, 4000) - 19.2f) < 1e-3f);
}
static void test_ao_sky_samples(void) {   // amostra no céu não conta, mesmo com o "céu" logo atrás do chão
    TOON_CAM c = CAMF; c.zfar = 1010;
    for (int y = 0; y < AG; y++) for (int x = 0; x < AG; x++) AD[y * AG + x] = y >= 32 ? 1.0f : (1000 - 4.0f * (32 - y)) / 1010.0f;
    CHECK(toon_ao_ref(AD, AG, AG, 32, 30, &c, 60, 0) < 0.02f);
}
static void test_ao_rot(void) {   // o ângulo inicial muda as amostras (o shader usa 16 valores)
    ad_fill(d_concave);
    float a0 = toon_ao_ref(AD, AG, AG, 32, 33, &CAMF, 60, 0), a5 = toon_ao_ref(AD, AG, AG, 32, 33, &CAMF, 60, 5);
    CHECK(fabsf(a0 - a5) > 1e-3f && a0 > 0 && a5 > 0);
}
static void test_ao_golden(void) {   // valores medidos: prendem a fórmula inteira (espiral, queda até R, intensidade)
    ad_fill(d_concave);
    CHECK(fabsf(toon_ao_ref(AD, AG, AG, 32, 33, &CAMF, 60, 0) - 0.2832f) < 0.005f);   // 26/11: margem sen 50°, ganho 2,2
    CHECK(fabsf(toon_ao_ref(AD, AG, AG, 32, 34, &CAMF, 60, 0) - 0.0963f) < 0.005f);
}
static float d_noisy(int x, int y) { unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u; return 1000 + (((h >> 8) % 1000) / 1000.0f - 0.5f) * 0.06f; }
static void test_ao_noisy_plane(void) {   // ruído de ±0,03 unidade num chão de frente: a margem de 0,1 segura
    ad_fill(d_noisy);
    float mx = 0;
    for (int y = 16; y < 48; y += 3) for (int x = 16; x < 48; x += 3) { float a = toon_ao_ref(AD, AG, AG, x, y, &CAMF, 60, (x & 3) + 4 * (y & 3)); if (a > mx) mx = a; }
    CHECK(mx < 0.02f);
}
static void test_ao_flipped(void) {   // glOrtho com y invertido: a normal ainda vira para a câmera, e o canto côncavo escurece
    TOON_CAM c = CAMF; c.b = 32; c.t = -32;
    ad_fill(d_concave);
    CHECK(toon_ao_ref(AD, AG, AG, 32, 33, &c, 60, 0) > 0.15f);
}
// dobras rasas do terreno (26/11): o chão do jogo é feito de triângulos grandes com dobras de 10° a 25°; as sombras de
// contato marcavam cada dobra com uma linha escura. Até 25° a dobra não escurece; o canto de 90° continua
static float d_crease16(int x, int y) { (void)x; return y >= 32 ? 1000 : 1000 - 0.45f * (32 - y); }   // dobra de ~16°
static float d_crease22(int x, int y) { (void)x; return y >= 32 ? 1000 : 1000 - 0.63f * (32 - y); }   // dobra de ~22°
static float d_crease40(int x, int y) { (void)x; return y >= 32 ? 1000 : 1000 - 1.311f * (32 - y); }   // dobra de ~40°
static float ao_max(float (*D)(int, int)) { ad_fill(D); float m = 0; for (int y = 26; y <= 34; y++) { float a = ao(32, y, &CAMF); if (a > m) m = a; } return m; }
static void test_ao_shallow_crease(void) {
    CHECK(ao_max(d_crease16) < 0.02f && ao_max(d_crease22) < 0.02f);
    CHECK(ao_max(d_crease40) < 0.02f);                      // dobras do Reino Babuíno chegam a ~40° (fotos de 26/11, 18:31)
    CHECK(ao_max(d_concave) > 0.3f);                         // parede (~69°): o canto segue escuro como antes (0,38)
}
static int near1(float a, float b, float e) { return fabsf(a - b) <= e; }
static void test_bounce_chroma(void) {   // cor rebatida: proporção r:g:b, puxada para o neutro onde há pouco em volta
    float o[3], g[3] = { 0.2f, 0.6f, 0.2f }, z[3] = { 0, 0, 0 }, gray[3] = { 0.4f, 0.4f, 0.4f };
    toon_bounce_chroma(g, 0, 12, gray, o);                          // nada em volta: neutro
    CHECK(near1(o[0], 1 / 3.f, 1e-5f) && near1(o[1], 1 / 3.f, 1e-5f) && near1(o[2], 1 / 3.f, 1e-5f));
    toon_bounce_chroma(z, 4, 12, gray, o);                          // em volta só preto: neutro (sem cor para tingir)
    CHECK(near1(o[0], 1 / 3.f, 1e-5f) && near1(o[1], 1 / 3.f, 1e-5f));
    float acc[3] = { 0.2f * 1, 0.6f * 1, 0.2f * 1 };                // peso 1 em 12 amostras: quantidade = min(1, 12·1/12) = 1
    toon_bounce_chroma(acc, 1, 12, gray, o);                        // grama nos pés cinza: a cor toda
    CHECK(near1(o[0], 0.2f, 1e-4f) && near1(o[1], 0.6f, 1e-4f) && near1(o[2], 0.2f, 1e-4f));
    toon_bounce_chroma(acc, 1, 12, NULL, o);                        // sem a cor de quem recebe: como no cinza
    CHECK(near1(o[1], 0.6f, 1e-4f));
    float half[3] = { 0.2f * 0.5f, 0.6f * 0.5f, 0.2f * 0.5f };      // peso 0,5: metade do caminho até a cor
    toon_bounce_chroma(half, 0.5f, 12, gray, o);
    CHECK(near1(o[1], (1 / 3.f + 0.6f) / 2, 1e-4f) && near1(o[0] + o[1] + o[2], 1, 1e-5f));
}
static void test_bounce_same_color(void) {   // grama em grama (dobra do terreno): nada a tingir (os "raios verdes")
    float o[3], acc[3] = { 0.2f, 0.6f, 0.2f }, grass[3] = { 0.1f, 0.3f, 0.1f }, wood[3] = { 0.5f, 0.33f, 0.17f };
    toon_bounce_chroma(acc, 1, 12, grass, o);                       // mesma proporção, mais escura: neutro
    CHECK(near1(o[0], 1 / 3.f, 1e-4f) && near1(o[1], 1 / 3.f, 1e-4f) && near1(o[2], 1 / 3.f, 1e-4f));
    toon_bounce_chroma(acc, 1, 12, wood, o);                        // grama na madeira: cor bem diferente, a cor toda
    CHECK(near1(o[0], 0.2f, 1e-4f) && near1(o[1], 0.6f, 1e-4f));
    float mid[3] = { 0.25f, 0.45f, 0.25f };                         // meio do caminho entre o cinza e a grama: parte
    toon_bounce_chroma(acc, 1, 12, mid, o);
    CHECK(o[1] > 1 / 3.f + 0.02f && o[1] < 0.6f - 0.02f && near1(o[0] + o[1] + o[2], 1, 1e-5f));
}
static void test_light_factor(void) {    // fator final sobre a cor do jogo, de 0 a 2
    float o[3], neu[3] = { 1 / 3.f, 1 / 3.f, 1 / 3.f }, gr[3] = { 0.2f, 0.6f, 0.2f };
    toon_light_factor(0, neu, 0.6f, 0.3f, o);                       // nada em volta: 1
    CHECK(near1(o[0], 1, 1e-5f) && near1(o[1], 1, 1e-5f) && near1(o[2], 1, 1e-5f));
    toon_light_factor(0.5f, neu, 0.6f, 0, o);                       // só as sombras de contato: 1 − 0,6·0,5
    CHECK(near1(o[0], 0.7f, 1e-5f));
    toon_light_factor(0, gr, 0.6f, 0.5f, o);                        // rebatida verde: tinge sem mudar o brilho médio
    CHECK(o[1] > 1.1f && o[0] < 0.9f && near1((o[0] + o[1] + o[2]) / 3, 1, 1e-4f));
    float hot[3] = { 1, 0, 0 };
    toon_light_factor(0, hot, 0, 1, o);                             // nunca passa de 2 nem fica negativo
    CHECK(o[0] <= 2.0f && o[1] >= 0 && o[2] >= 0);
}
// profundidade do pré-passe (28/11): captura do Night em Granwich. Dois triângulos do chão quase no mesmo plano (1,5°)
// e com a mesma cor, com um canto muito perto da câmera (D = 108, fora da tela). Com a profundidade interpolada em
// linha reta na tela, as sombras de contato viam uma dobra falsa de ~90° e riscavam a aresta de preto; a profundidade
// certa (1/D em linha reta) deixa o chão liso.
#define PG 128
static float PD[PG * PG];
static const float T301[3][3] = { { 17272.9f, -6866.5f, -108.2f }, { 2520.0f, -476.3f, -997.1f }, { 816.0f, -217.1f, -1434.8f } };
static const float T302[3][3] = { { 816.0f, -217.1f, -1434.8f }, { 983.6f, -1155.5f, -530.2f }, { 17272.9f, -6866.5f, -108.2f } };
static const TOON_CAM CAMG = { 0, 0, PG, PG, 936, 1064, -354, -226, 1500, 65536 };   // 1 pixel = 1 unidade, em volta da aresta
static int bary(const float (*t)[3], float x, float y, float w[3]) {
    float d = (t[1][1] - t[2][1]) * (t[0][0] - t[2][0]) + (t[2][0] - t[1][0]) * (t[0][1] - t[2][1]);
    w[0] = ((t[1][1] - t[2][1]) * (x - t[2][0]) + (t[2][0] - t[1][0]) * (y - t[2][1])) / d;
    w[1] = ((t[2][1] - t[0][1]) * (x - t[2][0]) + (t[0][0] - t[2][0]) * (y - t[2][1])) / d;
    w[2] = 1 - w[0] - w[1];
    return w[0] >= -1e-6f && w[1] >= -1e-6f && w[2] >= -1e-6f;
}
static void pd_fill(int certo) {   // certo = 1: toon_pre_depth01; 0: D em linha reta na tela (como era)
    for (int y = 0; y < PG; y++) for (int x = 0; x < PG; x++) {
        float sx = CAMG.l + (x + 0.5f), sy = CAMG.b + (y + 0.5f), w[3], D[3], v = 1;
        const float (*t)[3] = bary(T301, sx, sy, w) ? T301 : bary(T302, sx, sy, w) ? T302 : NULL;
        if (t) {
            for (int k = 0; k < 3; k++) D[k] = toon_pre_dist(t[k][2]);
            v = certo ? toon_pre_depth01(D, w, 65536) : (w[0] * D[0] + w[1] * D[1] + w[2] * D[2]) / 65536;
        }
        PD[y * PG + x] = v;
    }
}
static float pd_edge_max(void) {   // maior sombra a até 4 pixels da aresta comum
    float mx = 0, ax = 816.0f, ay = -217.1f, ex = 17272.9f - ax, ey = -6866.5f - ay, L = sqrtf(ex * ex + ey * ey);
    for (int y = 16; y < PG - 16; y++) for (int x = 16; x < PG - 16; x++) {
        float sx = CAMG.l + (x + 0.5f) - ax, sy = CAMG.b + (y + 0.5f) - ay;
        if (fabsf(ex * sy - ey * sx) / L > 4) continue;
        float a = toon_ao_ref(PD, PG, PG, x, y, &CAMG, 120, (x & 3) + 4 * (y & 3));
        if (a > mx) mx = a;
    }
    return mx;
}
static void test_pre_depth(void) {
    CHECK(toon_pre_dist(-1434.8f) == 1434.8f && toon_pre_dist(0) == 1 && toon_pre_dist(5) == 6);   // regra do ip_div
    float D[3] = { 100, 400, 1000 }, a[3] = { 1, 0, 0 }, m[3] = { 0.5f, 0.5f, 0 };
    CHECK(near1(toon_pre_depth01(D, a, 65536), 100 / 65536.f, 1e-7f));      // no canto: a distância do canto
    CHECK(near1(toon_pre_depth01(D, m, 65536), 160 / 65536.f, 1e-7f));      // no meio: 1/(0,5/100 + 0,5/400) = 160
    float far[3] = { 70000, 70000, 70000 };
    CHECK(toon_pre_depth01(far, a, 65536) == 1);                           // além do plano de longe: 1 (céu)
}
static void test_pre_depth_granwich(void) {
    pd_fill(0); CHECK(pd_edge_max() > 0.15f);   // como era: a aresta escurece (a linha preta das fotos)
    pd_fill(1); CHECK(pd_edge_max() < 0.02f);   // profundidade certa: chão liso
}
// longe (28/11): com a profundidade certa, as dobras côncavas do fundo do cenário (o "céu" de Granwich, a ~20000)
// apareciam riscadas. Sombra de contato é para perto: some aos poucos entre 10000 e 16000.
static float g_far;
static const TOON_CAM CAMK = { 0, 0, AG, AG, -32, 32, -32, 32, 1500, 65536 };   // K e raio do jogo (1500, 120)
static float d_concave_far(int x, int y) { (void)x; return y >= 32 ? g_far : g_far - 2.56f * (g_far / 1500) * (32 - y); }   // canto de ~69°
static float ao_at(float D) {
    g_far = D; ad_fill(d_concave_far); float m = 0;
    for (int y = 26; y <= 34; y++) { float a = toon_ao_ref(AD, AG, AG, 32, y, &CAMK, 120, 0); if (a > m) m = a; }
    return m;
}
static void test_ao_far(void) {
    CHECK(ao_at(5000) > 0.15f);                              // perto: o canto escurece como antes
    CHECK(ao_at(20000) == 0);                                // fundo do cenário: nada
    float mid = ao_at(13000), ref = ao_at(9000);
    CHECK(ref > 0.3f && mid > 0.4f * ref && mid < 0.6f * ref);   // 13000, no meio do caminho: metade (o canto é o mesmo, maior)
}
static void test_pre_zfar(void) {   // revisão de 28/11: a profundidade certa só com as sombras de contato ligadas
    CHECK(toon_pre_zfar(1, 1, 0, 65536) == 65536);           // ligadas: D/(longe - perto)
    CHECK(toon_pre_zfar(1, 1, 100, 65536) == 65436);
    CHECK(toon_pre_zfar(0, 1, 0, 65536) == 0);               // desligadas: a profundidade do GL, o traço como antes
    CHECK(toon_pre_zfar(1, 0, 0, 65536) == 0);               // sem glOrtho
    CHECK(toon_pre_zfar(1, 1, 500, 500) == 0);               // glOrtho sem profundidade
}
int main(void) {
    test_collect_classes(); test_collect_blend(); test_collect_state(); test_collect_viewports(); test_collect_cap(); test_collect_lists(); test_collect_translucent();
    test_edge(); test_radius(); test_gl_names();
    if (!toon_nwork_init(&NW, 1024, 1024)) { printf("FALHOU: sem memoria\n"); return 1; }
    test_view(); test_shade(); test_normals_facing(); test_normals_shared(); test_normals_closed(); test_normals_lonely();
    test_normals_behind(); test_normals_hud(); test_normals_translucent(); test_normals_src(); test_normals_cap();
    test_normals_bowl(); test_normals_tube(); test_normals_missing(); test_normals_load();
    test_cam_view(); test_ao_radius(); test_ao_flat(); test_ao_corner(); test_ao_halo(); test_ao_sky(); test_ao_viewport();
    test_cam_view_y(); test_ao_radius_scale(); test_ao_sky_samples(); test_ao_rot(); test_ao_noisy_plane(); test_ao_flipped(); test_ao_golden();
    test_ao_shallow_crease(); test_pre_depth(); test_pre_depth_granwich(); test_ao_far(); test_pre_zfar();
    test_bounce_chroma(); test_bounce_same_color(); test_light_factor();
    toon_nwork_free(&NW);
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
