// Testes do ajuste de cor do menu Vídeo (rodam no Linux): bash build.sh
#include <math.h>
#include <stdio.h>
#include "../src/coloradj.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

static void test_rgb2hsi(void) {
    double h, s, i;
    ca_rgb2hsi(1, 0, 0, &h, &s, &i); CHECK(NEAR(h, 0) && NEAR(s, 1) && NEAR(i, 1.0 / 3));
    ca_rgb2hsi(0, 1, 0, &h, &s, &i); CHECK(NEAR(h, 120) && NEAR(s, 1));
    ca_rgb2hsi(0, 0, 1, &h, &s, &i); CHECK(NEAR(h, 240) && NEAR(s, 1));
    ca_rgb2hsi(.5, .5, .5, &h, &s, &i); CHECK(h == 0 && s == 0 && NEAR(i, .5));
}
static void test_roundtrip(void) {
    static const double c[][3] = { { .8, .4, .2 }, { .1, .7, .3 }, { .3, .2, .9 }, { .9, .9, .1 }, { .6, .1, .6 } };
    for (int k = 0; k < 5; k++) {
        double h, s, i, r, g, b;
        ca_rgb2hsi(c[k][0], c[k][1], c[k][2], &h, &s, &i);
        ca_hsi2rgb(h, s, i, &r, &g, &b);
        CHECK(NEAR(r, c[k][0]) && NEAR(g, c[k][1]) && NEAR(b, c[k][2]));
    }
}
static void test_fix_wrap(void) {   // 0x407d30 grava só o byte baixo de cor·255 truncado: 382 vira 126
    unsigned char red[3] = { 255, 0, 0 }, g1[3] = { 126, 0, 0 };            // vermelho com intensidade ·1,5: r = 1,5
    CHECK(ca_fix_wrap(red, g1, 0, 1, 1.5) == 1 && g1[0] == 255 && g1[1] == 0 && g1[2] == 0);
    unsigned char c[3] = { 100, 50, 25 }, g2[3] = { 120, 60, 30 };           // sem estouro: fica o que o jogo gravou
    CHECK(ca_fix_wrap(c, g2, 0, 1, 1.2) == 0 && g2[0] == 120 && g2[1] == 60 && g2[2] == 30);
    unsigned char w[3] = { 250, 250, 250 }, g3[3] = { 250, 250, 250 };       // cinza: I no máximo 1, sem estouro
    CHECK(ca_fix_wrap(w, g3, 0, 1, 2) == 0 && g3[0] == 250);
}

// 0.15: o ajuste do menu Vídeo sai das paletas e vai para o fim da cena (cor já com a luz); ca_adjust é a mesma conta
// do jogo numa cor de 0 a 1, com cada canal limitado a 0..1 (o shader do fim da cena faz igual, linha a linha)
static void test_adjust_identity(void) {
    CHECK(ca_is_identity(0, 1, 1) && ca_is_identity(360, 1, 1));
    CHECK(!ca_is_identity(0, 1, 1.81) && !ca_is_identity(0, 0.9, 1) && !ca_is_identity(30, 1, 1));
    static const double c[][3] = { { .8, .4, .2 }, { 0, 0, 0 }, { 1, 1, 1 }, { .3, .2, .9 } };
    for (int k = 0; k < 4; k++) {
        double o[3]; ca_adjust(c[k], 0, 1, 1, o);
        CHECK(NEAR(o[0], c[k][0]) && NEAR(o[1], c[k][1]) && NEAR(o[2], c[k][2]));
    }
}
static void test_adjust_brightness(void) {           // brilho 1,81 (o do Night): a pele cheia passa de 1 e é cortada
    const double v = 1.8148318976163864, skin[3] = { 200 / 255.0, 139 / 255.0, 92 / 255.0 };
    double o[3]; ca_adjust(skin, 0, 1, v, o);
    const double i0 = (200 + 139 + 92) / 765.0;      // I · 1,81 = 1,02: o jogo limita I em 1, e o vermelho ainda passa de 1
    CHECK(NEAR(o[0], 1) && NEAR(o[1], 139 / 255.0 / i0) && NEAR(o[2], 92 / 255.0 / i0));
    const double lit[3] = { skin[0] * .36, skin[1] * .36, skin[2] * .36 };   // a mesma pele já com a luz: nada passa de 1
    ca_adjust(lit, 0, 1, v, o);
    CHECK(NEAR(o[0], lit[0] * v) && NEAR(o[1], lit[1] * v) && NEAR(o[2], lit[2] * v));
    const double blk[3] = { 0, 0, 0 }; ca_adjust(blk, 0, 1, v, o);
    CHECK(o[0] == 0 && o[1] == 0 && o[2] == 0);
}
static void test_adjust_hue_sat(void) {
    const double red[3] = { .6, 0, 0 }; double o[3];
    ca_adjust(red, 120, 1, 1, o);                     // matiz +120: vermelho vira verde, mesma intensidade
    CHECK(NEAR(o[0], 0) && NEAR(o[1], .6) && NEAR(o[2], 0));
    const double c[3] = { .8, .4, .2 };
    ca_adjust(c, 0, 0, 1, o);                         // saturação 0: cinza com a intensidade da cor
    CHECK(NEAR(o[0], .4667) && NEAR(o[1], .4667) && NEAR(o[2], .4667));
    const double br[3] = { .3, .2, .1 };              // saturação 3: S passa de 1 e fica em 1 (sem o limite, r = 0,5)
    ca_adjust(br, 0, 3, 1, o);
    CHECK(NEAR(o[0], .4) && NEAR(o[1], .2) && NEAR(o[2], 0));
}

int main(void) {
    test_rgb2hsi(); test_roundtrip(); test_fix_wrap();
    test_adjust_identity(); test_adjust_brightness(); test_adjust_hue_sat();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
