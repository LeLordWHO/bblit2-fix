// Testes da medição dos quadros (src/fx.c), rodam no Linux: bash build.sh
#include <stdio.h>
#include <math.h>
#include "../src/fx.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b, e) (fabs((double)(a) - (double)(b)) <= (e))

static void test_frame_stats(void) {
    float ms[200], avg = -1, low = -1;
    for (int i = 0; i < 100; i++) ms[i] = 7;
    int st = -1;
    fx_frame_stats(ms, 100, &avg, &low, &st);
    CHECK(NEAR(avg, 1000 / 7.0, 1e-3) && NEAR(low, 1000 / 7.0, 1e-3) && st == 0);      // ritmo constante: os dois iguais
    ms[37] = 50;                                                          // um soluço de 50 ms em 100 quadros
    fx_frame_stats(ms, 100, &avg, &low, &st);
    CHECK(NEAR(avg, 100 / (99 * 0.007 + 0.050), 1e-2) && NEAR(low, 20, 1e-3) && st == 0);
    for (int i = 0; i < 200; i++) ms[i] = i < 198 ? 7 : (i == 198 ? 30 : 10);   // 200 quadros: o 1% são os 2 piores
    fx_frame_stats(ms, 200, &avg, &low, &st);
    CHECK(NEAR(low, 1000 / 20.0, 1e-3) && NEAR(avg, 200000.0 / (198 * 7 + 40), 1e-2));
    CHECK(ms[198] == 30 && ms[199] == 10);                                // a lista do chamador não é reordenada
    fx_frame_stats(ms, 0, &avg, &low, &st);
    CHECK(avg == 0 && low == 0 && st == 0);
    fx_frame_stats(NULL, 5, &avg, &low, &st);
    CHECK(avg == 0 && low == 0 && st == 0);
    for (int i = 0; i < 100; i++) ms[i] = 7;
    ms[50] = 94000;                                                       // jogo coberto por 94 s: uma parada, fora da conta
    fx_frame_stats(ms, 100, &avg, &low, &st);
    CHECK(st == 1 && NEAR(avg, 1000 / 7.0, 1e-3) && NEAR(low, 1000 / 7.0, 1e-3));
    ms[50] = FX_STALL_MS;                                                 // exatamente 1 s ainda conta como quadro
    fx_frame_stats(ms, 100, &avg, &low, &st);
    CHECK(st == 0 && NEAR(low, 1, 1e-3));
    float one = 10;
    fx_frame_stats(&one, 1, &avg, &low, &st);                             // um quadro só: ele mesmo é o 1%
    CHECK(NEAR(avg, 100, 1e-3) && NEAR(low, 100, 1e-3));
    for (int i = 0; i < 101; i++) ms[i] = i < 99 ? 5 : 10;                 // 101 quadros: o 1% são os 2 piores
    fx_frame_stats(ms, 101, &avg, &low, &st);
    CHECK(NEAR(low, 100, 1e-3));
}

int main(void) {
    test_frame_stats();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
