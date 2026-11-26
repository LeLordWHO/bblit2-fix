// Testes da tela de Som em 16:9 (rodam no Linux): bash build.sh
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/som16.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *LAYOUT =
    "; som 16:9\r\n[fundo]\r\nw=2688\r\nh=1512\r\n"
    "[barra0]\r\nnome=M\xfasica\r\ninicio=920\r\nfim=1760\r\nfaixa=900,724\r\npuxador_y=714\r\n"
    "area=900,724,1790,796\r\nmenos=804,740,870,780\r\nmais=1810,720,1884,800\r\n"
    "[barra1]\r\nnome=Efeitos Sonoros\r\ninicio=920\r\nfim=1760\r\nfaixa=900,980\r\npuxador_y=970\r\n"
    "area=900,980,1790,1052\r\nmenos=804,996,870,1036\r\nmais=1810,976,1884,1056\r\n"
    "[voltar]\r\nnome=Voltar\r\nicone=460,1210\r\nbrilho=360,1110\r\nrotulo=440,1386\r\nrotulo_hl=440,1386\r\n"
    "area=440,1200,668,1480\r\n";

static void test_parse(void) {
    S16_LAYOUT L;
    CHECK(s16_parse(LAYOUT, &L) == 1);
    CHECK(L.w == 2688 && L.h == 1512);
    CHECK(!strcmp(L.bar[0].name, "M\xfasica") && !strcmp(L.bar[1].name, "Efeitos Sonoros"));
    CHECK(L.bar[1].x0 == 920 && L.bar[1].x1 == 1760 && L.bar[1].strip_x == 900 && L.bar[1].strip_y == 980);
    CHECK(L.bar[0].knob_y == 714 && L.bar[0].minus.x0 == 804 && L.bar[0].plus.y1 == 800 && L.bar[0].area.x1 == 1790);
    CHECK(!strcmp(L.back.name, "Voltar") && L.back.icon_x == 460 && L.back.hl_y == 1386 && L.back.area.y1 == 1480);
    char cut[1024]; snprintf(cut, sizeof cut, "%s", LAYOUT);
    *strstr(cut, "[barra1]") = 0;                                 // sem a segunda barra
    CHECK(s16_parse(cut, &L) == 0);
}

static void test_match(void) {
    S16_LAYOUT L; s16_parse(LAYOUT, &L);
    S16_GITEM g[] = {                                             // a tela do log de 26/11 (menu 4)
        { 4, 0, -1, 0, "xxx" }, { 0, 1, 2, -1, "-" }, { 2, 1, -1, 0, "M\xfasica" }, { 0, 1, 2, 1, "+" },
        { 0, 1, 5, -1, "-" }, { 2, 1, -1, 0, "Efeitos Sonoros" }, { 0, 1, 5, 1, "+" }, { 4, 1, -1, 0, "Voltar" } };
    int bar[2], minus[2], plus[2], back;
    CHECK(s16_match(&L, g, 8, bar, minus, plus, &back) == 1);
    CHECK(bar[0] == 2 && bar[1] == 5 && minus[0] == 1 && minus[1] == 4 && plus[0] == 3 && plus[1] == 6 && back == 7);
    S16_GITEM extra[9]; memcpy(extra, g, sizeof g); extra[8] = (S16_GITEM){ 4, 1, -1, 0, "Controles" };
    CHECK(s16_match(&L, extra, 9, bar, minus, plus, &back) == 0);   // outro clicável visível: não é a de Som
    S16_GITEM cross[8]; memcpy(cross, g, sizeof g); cross[3].link = 5;  // o "+" da Música ligado à outra barra
    CHECK(s16_match(&L, cross, 8, bar, minus, plus, &back) == 0);
    S16_GITEM hidden[8]; memcpy(hidden, g, sizeof g); hidden[7].visible = 0;
    CHECK(s16_match(&L, hidden, 8, bar, minus, plus, &back) == 0);   // sem o Voltar
}

static void test_fill_and_knob(void) {
    S16_LAYOUT L; s16_parse(LAYOUT, &L);
    CHECK(s16_fill_px(&L, 0, 0.0f) == 20 && s16_fill_px(&L, 0, 1.0f) == 860);   // 920-900 + v*(1760-920)
    CHECK(s16_fill_px(&L, 0, 0.5f) == 440);
    CHECK(s16_fill_px(&L, 0, -0.2f) == 20 && s16_fill_px(&L, 0, 1.7f) == 860 && s16_fill_px(&L, 0, NAN) == 20);
    CHECK(s16_knob_cx(&L, 1, 0.0f) == 920 && s16_knob_cx(&L, 1, 0.5f) == 1340 && s16_knob_cx(&L, 1, 1.0f) == 1760);
    CHECK(s16_knob_cx(&L, 1, NAN) == 920 && s16_knob_cx(&L, 1, 3.0f) == 1760);
}

static void test_hit(void) {
    S16_LAYOUT L; s16_parse(LAYOUT, &L);
    M16_FIT f = m16_fit(2688, 1512, 2560, 1440);
    int k = -9;
#define AT(r) (int)(f.ox + ((r).x0 + (r).x1) / 2.0 * f.s), (int)(f.oy + ((r).y0 + (r).y1) / 2.0 * f.s)
    CHECK(s16_hit(&L, f, AT(L.bar[1].area), &k) == S16_BAR && k == 1);
    CHECK(s16_hit(&L, f, AT(L.bar[0].minus), &k) == S16_MINUS && k == 0);
    CHECK(s16_hit(&L, f, AT(L.bar[1].plus), &k) == S16_PLUS && k == 1);
    CHECK(s16_hit(&L, f, AT(L.back.area), &k) == S16_BACK);
    CHECK(s16_hit(&L, f, 5, 5, &k) == S16_NONE);
#undef AT
}

static void test_lit_bar(void) {
    int bar[2] = { 2, 5 }, minus[2] = { 1, 4 }, plus[2] = { 3, 6 };
    CHECK(s16_lit_bar(bar, minus, plus, 4) == 1 && s16_lit_bar(bar, minus, plus, 2) == 0 && s16_lit_bar(bar, minus, plus, 3) == 0);
    CHECK(s16_lit_bar(bar, minus, plus, 7) == -1 && s16_lit_bar(bar, minus, plus, -1) == -1);
}

int main(void) {
    test_parse(); test_match(); test_fill_and_knob(); test_hit(); test_lit_bar();
    printf("%s: %d/%d verificações ok\n", __FILE__, g_run - g_fail, g_run);
    return g_fail != 0;
}
