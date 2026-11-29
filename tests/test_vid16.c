// Testes da tela de Vídeo em 16:9 (rodam no Linux): bash build.sh
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/vid16.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *LAYOUT =
    "; video 16:9\r\n[fundo]\r\nw=2688\r\nh=1512\r\n"
    "[res0]\r\nnome=320 X 240\r\ncaixa=950,462\r\ntexto=1030,474\r\narea=940,450,1500,540\r\n"
    "[res1]\r\nnome=512 X 384\r\ncaixa=950,588\r\ntexto=1030,598\r\narea=940,576,1500,664\r\n"
    "[res2]\r\nnome=640 X 480\r\ncaixa=950,714\r\ntexto=1030,724\r\narea=940,702,1500,790\r\n"
    "[res3]\r\nnome=800 X 600\r\ncaixa=950,840\r\ntexto=1030,848\r\narea=940,828,1500,916\r\n"
    "[res4]\r\nnome=1024 X 768\r\ncaixa=950,966\r\ntexto=1030,974\r\narea=940,954,1500,1042\r\n"
    "[res5]\r\ncaixa=950,1092\r\ntexto=1030,1098\r\narea=940,1080,1500,1168\r\n"
    "[opcao0]\r\nnome=Com Placa 3D\r\ncaixa=1578,462\r\ntexto=1640,450\r\narea=1570,450,2140,540\r\n"
    "[opcao1]\r\nnome=Sem Placa 3D\r\ncaixa=1578,588\r\ntexto=1640,576\r\narea=1570,576,2140,664\r\n"
    "[opcao2]\r\nnome=Baixo\r\ncaixa=1578,840\r\ntexto=1640,828\r\narea=1570,828,1900,916\r\n"
    "[opcao3]\r\nnome=M\xe9" "dio\r\ncaixa=1578,966\r\ntexto=1640,950\r\narea=1570,954,1900,1042\r\n"
    "[opcao4]\r\nnome=Alto\r\ncaixa=1578,1092\r\ntexto=1640,1080\r\narea=1570,1080,1900,1168\r\n"
    "[glifos]\r\nletras=0123456789x\r\nx=0,60,120,180,240,300,360,420,480,540,600\r\n"
    "larg=60,60,60,60,60,60,60,60,60,60,56\r\navanco=46,30,44,44,46,44,46,42,46,46,40\r\nespaco=14\r\norigem=8,10\r\n"
    "[barra]\r\nnome=Brilho\r\ninicio=924\r\nfim=1764\r\nfaixa=900,1280\r\npuxador_y=1268\r\n"
    "area=900,1268,1788,1358\r\nmenos=810,1290,886,1336\r\nmais=1804,1278,1876,1348\r\n"
    "[voltar]\r\nnome=Voltar\r\nicone=456,1200\r\nbrilho=380,1124\r\nrotulo=436,1404\r\nrotulo_hl=436,1404\r\n"
    "area=436,1200,680,1496\r\n";

static void test_parse(void) {
    V16_LAYOUT L;
    CHECK(v16_parse(LAYOUT, &L) == 1);
    CHECK(L.w == 2688 && L.h == 1512);
    CHECK(!strcmp(L.res[0].name, "320 X 240") && !strcmp(L.res[4].name, "1024 X 768") && !L.res[5].name[0]);
    CHECK(L.res[5].box_x == 950 && L.res[5].box_y == 1092 && L.res[5].text_x == 1030 && L.res[5].area.y1 == 1168);
    CHECK(!strcmp(L.opt[3].name, "M\xe9" "dio") && L.opt[4].text_y == 1080 && L.opt[2].area.x1 == 1900);
    CHECK(!strcmp(L.gl.chars, "0123456789x") && L.gl.x[10] == 600 && L.gl.w[10] == 56 && L.gl.adv[1] == 30);
    CHECK(L.gl.space == 14 && L.gl.pen_dx == 8 && L.gl.cap_dy == 10);
    CHECK(!strcmp(L.bar.name, "Brilho") && L.bar.x0 == 924 && L.bar.x1 == 1764 && L.bar.strip_y == 1280);
    CHECK(L.bar.knob_y == 1268 && L.bar.minus.x0 == 810 && L.bar.plus.y1 == 1348 && L.bar.area.x1 == 1788);
    CHECK(!strcmp(L.back.name, "Voltar") && L.back.icon_x == 456 && L.back.hl_y == 1404 && L.back.area.y1 == 1496);
    char cut[4096]; snprintf(cut, sizeof cut, "%s", LAYOUT);
    *strstr(cut, "[res5]") = 0;                                    // sem a linha do monitor (e o resto)
    CHECK(v16_parse(cut, &L) == 0);
    snprintf(cut, sizeof cut, "%s", LAYOUT);
    char *p = strstr(cut, "avanco="); p[7] = 'z';                  // avanço ilegível
    CHECK(v16_parse(cut, &L) == 0);
    snprintf(cut, sizeof cut, "%s", LAYOUT);
    p = strstr(cut, "letras="); p[11] = '\n';                 // letras a menos que glifos ("0123")
    CHECK(v16_parse(cut, &L) == 0);
}

// a tela do log de 28/11, 22:22:45 (menu 3, quatro painéis)
static V16_GITEM G[] = {
    { 4, 0, 0, -1, 0, "xxx" }, { 3, 1, 0, -1, 0, "Resolu\xe7\xe3o" }, { 3, 1, 0, -1, 0, "Renderiza\xe7\xe3o" },
    { 3, 1, 0, -1, 0, "N\xedvel de Detalhes" }, { 0, 1, 0, 5, -1, "-" }, { 2, 1, 0, -1, 0, "Brilho" },
    { 0, 1, 0, 5, 1, "+" }, { 4, 1, 0, -1, 0, "Voltar" },
    { 1, 0, 0, -1, 0, "320 X 240" }, { 1, 0, 0, -1, 0, "512 X 384" }, { 1, 1, 0, -1, 0, "640 X 480" },
    { 1, 1, 0, -1, 0, "800 X 600" }, { 1, 1, 0, -1, 0, "1024 X 768" },
    { 1, 1, 1, -1, 0, "Com Placa 3D" }, { 1, 1, 0, -1, 0, "Sem Placa 3D" },
    { 1, 1, 0, -1, 0, "Baixo" }, { 1, 1, 0, -1, 0, "M\xe9" "dio" }, { 1, 1, 1, -1, 0, "Alto" } };
enum { NG = sizeof G / sizeof G[0] };

static void test_match(void) {
    V16_LAYOUT L; v16_parse(LAYOUT, &L);
    V16_SCREEN S;
    CHECK(v16_match(&L, G, NG, &S) == 1);
    CHECK(S.res[0] == 8 && S.res[4] == 12 && S.opt[0] == 13 && S.opt[4] == 17);
    CHECK(S.bar == 5 && S.minus == 4 && S.plus == 6 && S.back == 7);
    V16_GITEM g[NG + 1]; memcpy(g, G, sizeof G);
    g[NG] = (V16_GITEM){ 4, 1, 0, -1, 0, "Controles" };
    CHECK(v16_match(&L, g, NG + 1, &S) == 0);                    // outro clicável visível: não é a de Vídeo
    memcpy(g, G, sizeof G); g[15].visible = 0;
    CHECK(v16_match(&L, g, NG, &S) == 0);                        // opção escondida: não é a tela do pacote
    memcpy(g, G, sizeof G); g[6].link = -1;
    CHECK(v16_match(&L, g, NG, &S) == 0);                        // "+" sem a barra
    memcpy(g, G, sizeof G); g[12].name = "1280 X 1024";
    CHECK(v16_match(&L, g, NG, &S) == 0);                        // falta uma resolução
    memcpy(g, G, sizeof G); g[5].name = "M\xfasica";
    CHECK(v16_match(&L, g, NG, &S) == 0);                        // a barra do Som
}

static void test_states(void) {
    // 0..4: pelo jogo
    CHECK(v16_res_state(0, 0, 0, 2560, 1440, 2560, 1440) == 0);   // escondida
    CHECK(v16_res_state(0, 0, 1, 2560, 1440, 2560, 1440) == 3);   // escondida e marcada: apagada, com a marca
    CHECK(v16_res_state(2, 1, 0, 2560, 1440, 2560, 1440) == 1);
    CHECK(v16_res_state(4, 1, 1, 1024, 768, 2560, 1440) == 2);
    // 5: a do monitor
    CHECK(v16_res_state(5, 1, 0, 2560, 1440, 2560, 1440) == 2);
    CHECK(v16_res_state(5, 1, 0, 1024, 768, 2560, 1440) == 1);
    CHECK(v16_res_state(5, 1, 1, 2560, 1440, 2560, 1440) == 1);   // o 1024 acabou de ser marcado: o jogo grava depois
    CHECK(v16_res_state(5, 1, 0, 1920, 1440, 1920, 1440) == 2);   // aspect=1: a 4:3 do monitor
    CHECK(v16_res_state(5, 1, 0, 640, 480, 0, 0) == -1);          // native_res=0
    CHECK(v16_res_state(5, 1, 0, 1024, 768, 1024, 768) == -1);    // é uma das cinco
    CHECK(v16_native_ok(2560, 1440) == 1 && v16_native_ok(800, 600) == 0 && v16_native_ok(0, 1440) == 0);
    CHECK(v16_native_ok(1024, 600) == 0);                         // o jogo marca pela largura (0x4190b0): a 1024 x 768
    CHECK(v16_res_state(6, 1, 1, 0, 0, 0, 0) == -1 && v16_res_state(-1, 1, 1, 0, 0, 0, 0) == -1);
}

static void test_text(void) {
    char b[32];
    CHECK(v16_res_text(0, 2560, 1440, b, sizeof b) == 9 && !strcmp(b, "320 x 240"));
    CHECK(v16_res_text(4, 2560, 1440, b, sizeof b) == 10 && !strcmp(b, "1024 x 768"));
    CHECK(v16_res_text(5, 2560, 1440, b, sizeof b) == 11 && !strcmp(b, "2560 x 1440"));
    CHECK(v16_res_text(5, 0, 0, b, sizeof b) == 0);
    CHECK(v16_res_text(7, 2560, 1440, b, sizeof b) == 0);
    CHECK(v16_res_text(5, 2560, 1440, b, 6) == 0);                // não cabe
}

static void test_glyphs(void) {
    V16_LAYOUT L; v16_parse(LAYOUT, &L);
    int idx[16], x[16], w = 0;
    int n = v16_glyphs(&L, "10 x 2", idx, x, 16, &w);
    CHECK(n == 4);
    CHECK(idx[0] == 1 && x[0] == 0 && idx[1] == 0 && x[1] == 30);  // "1" avança 30
    CHECK(idx[2] == 10 && x[2] == 30 + 46 + 14);                   // espaço avança 14
    CHECK(idx[3] == 2 && x[3] == 90 + 40 + 14 && w == 144 + 44);
    CHECK(v16_glyphs(&L, "1A", idx, x, 16, &w) == -1);             // letra sem glifo
    CHECK(v16_glyphs(&L, "123456", idx, x, 3, &w) == 3);           // corta em max
}

static void test_hit_and_bar(void) {
    V16_LAYOUT L; v16_parse(LAYOUT, &L);
    M16_FIT f = m16_fit(L.w, L.h, 2560, 1440);                     // escala 0.952...
    int k = -1;
#define AT(px, py) v16_hit(&L, f, (int)(f.ox + (px) * f.s), (int)(f.oy + (py) * f.s), &k)
    CHECK(AT(1000, 1120) == V16_RES_ROW && k == 5);
    CHECK(AT(1200, 500) == V16_RES_ROW && k == 0);
    CHECK(AT(1700, 1000) == V16_OPT_ROW && k == 3);
    CHECK(AT(840, 1310) == V16_MINUS && AT(1830, 1310) == V16_PLUS && AT(1300, 1300) == V16_BAR);
    CHECK(AT(500, 1300) == V16_BACK);
    CHECK(AT(100, 100) == V16_NONE);
#undef AT
    CHECK(v16_hit(&L, (M16_FIT){ 0, 0, 0 }, 10, 10, &k) == V16_NONE);
    CHECK(v16_fill_px(&L, 0.0f) == 24 && v16_fill_px(&L, 1.0f) == 864);   // 924-900 + v*(1764-924)
    CHECK(v16_fill_px(&L, 2.0f) == 864 && v16_fill_px(&L, -1.0f) == 24 && v16_fill_px(&L, NAN) == 24);
    CHECK(v16_knob_cx(&L, 0.5f) == 1344);
}

static void test_brightness(void) {
    // a volta do jogo desfaz a ida corrigida: abrir a tela de Vídeo não muda mais o Brilho
    double v = 1.905;
    for (int i = 0; i < 20; i++) v = v16_brilho_valor(v16_brilho_barra(v));
    CHECK(fabs(v - 1.905) < 1e-5);
    double o = 1.905;                                             // a ida original (valor * 0.5) sobe a cada visita
    for (int i = 0; i < 3; i++) o = v16_brilho_valor((float)(o * 0.5));
    CHECK(o > 1.93);
    CHECK(fabs(v16_brilho_barra(0.25)) < 1e-6 && fabs(v16_brilho_barra(2.0) - 1.0f) < 1e-6);   // a faixa inteira da barra
    CHECK(fabs(v16_brilho_valor(0.5f) - 1.125) < 1e-9);
}

int main(void) {
    test_parse();
    test_match();
    test_states();
    test_text();
    test_glyphs();
    test_hit_and_bar();
    test_brightness();
    printf("vid16: %d verificacoes, %d falhas\n", g_run, g_fail);
    return g_fail != 0;
}
