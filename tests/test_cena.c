// B6, carregador do cenário: cc tests/test_cena.c src/cena.c
#include <stdio.h>
#include <string.h>
#include "../src/cena.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FALHOU %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void test_sig_from_name(void) {
    unsigned long long s = 0;
    CHECK(cena_sig_from_name("0046662713ca5455.bmp", &s) == 1 && s == 0x0046662713ca5455ULL);
    s = 0;
    CHECK(cena_sig_from_name("0046662713CA5455.BMP", &s) == 1 && s == 0x0046662713ca5455ULL);
    const char *ruins[] = { "fonte", "0046662713ca545.bmp", "0046662713ca54551.bmp", "0046662713ca5455.png",
                            "0046662713ca5455.bmp.bak", "zz46662713ca5455.bmp", "0000000000000000.bmp", "", ".bmp" };
    for (size_t i = 0; i < sizeof ruins / sizeof *ruins; i++) CHECK(cena_sig_from_name(ruins[i], &s) == 0);
}

static void test_idx(void) {
    CENA_IDX x = { 0 };
    CHECK(!cena_idx_has(&x, 1));                                     // vazio
    CHECK(cena_idx_add(&x, 5) && cena_idx_add(&x, 1) && cena_idx_add(&x, 9) && cena_idx_add(&x, 5));
    cena_idx_sort(&x);
    CHECK(x.n == 3);
    CHECK(cena_idx_has(&x, 1) && cena_idx_has(&x, 5) && cena_idx_has(&x, 9));
    CHECK(!cena_idx_has(&x, 4) && !cena_idx_has(&x, 10) && !cena_idx_has(&x, 0));
    cena_idx_free(&x);
    CHECK(x.n == 0 && x.v == NULL);
}

static void test_size_ok(void) {
    CHECK(cena_size_ok(32, 32, 128, 128) == 1);
    CHECK(cena_size_ok(32, 16, 128, 64) == 1);
    CHECK(cena_size_ok(32, 32, 128, 64) == 0);
    CHECK(cena_size_ok(32, 32, 64, 64) == 0);
    CHECK(cena_size_ok(0, 0, 0, 0) == 0);
}

static void test_tab(void) {
    CENA_TAB t = { 0 };
    uint32_t a[4] = { 1, 2, 3, 4 }, b[4] = { 20, 21, 22, 23 }, c[4] = { 5, 6, 7, 8 };
    CHECK(cena_tab_put(&t, 7, 0x11, 2, 2, 0x1908, a) != NULL);
    CHECK(cena_tab_put(&t, 9, 0x22, 2, 2, 0x1908, b) != NULL);
    CHECK(t.n == 2);
    a[0] = 99;                                                       // a tabela guarda uma cópia
    CENA_TEX *e = cena_tab_get(&t, 7);
    CHECK(e && e->orig[0] == 1 && e->sig == 0x11 && e->w == 2 && e->h == 2 && e->ifmt == 0x1908);
    CHECK(cena_tab_put(&t, 7, 0x33, 2, 2, 0x1908, c) != NULL);       // mesmo nome: troca a entrada
    CHECK(t.n == 2);
    e = cena_tab_get(&t, 7);
    CHECK(e && e->orig[0] == 5 && e->sig == 0x33);
    CHECK(cena_tab_drop(&t, 7) == 1 && cena_tab_get(&t, 7) == NULL);
    CHECK(cena_tab_drop(&t, 7) == 0);
    CHECK(cena_tab_get(&t, 9) && cena_tab_get(&t, 9)->orig[3] == 23);
    cena_tab_free(&t);
    CHECK(t.n == 0);
}

static void test_patch(void) {
    CENA_TAB t = { 0 };
    uint32_t z[8] = { 0 }, p[2] = { 10, 11 };
    CENA_TEX *e = cena_tab_put(&t, 3, 0x44, 4, 2, 0x1908, z);
    CHECK(e != NULL);
    CHECK(cena_tab_patch(e, 1, 1, 2, 1, p) == 1);
    CHECK(e->orig[5] == 10 && e->orig[6] == 11);
    int resto = 0; for (int i = 0; i < 8; i++) if (i != 5 && i != 6) resto |= (int)e->orig[i];
    CHECK(resto == 0);
    uint32_t antes[8]; memcpy(antes, e->orig, sizeof antes);
    CHECK(cena_tab_patch(e, 3, 1, 2, 1, p) == 0);                    // sai pela direita
    CHECK(cena_tab_patch(e, -1, 0, 1, 1, p) == 0);                   // sai pela esquerda
    CHECK(cena_tab_patch(e, 0, 1, 1, 2, p) == 0);                    // sai por baixo
    CHECK(memcmp(antes, e->orig, sizeof antes) == 0);
    cena_tab_free(&t);
}

static void test_cores(void) {   // revisão do B6: a mesma assinatura de desenho com outras cores fica com a original
    CENA_CORES c = { 0 };
    const char *txt = "# assinatura cores\n"
                      "0046662713ca5455 1111111111111111\n"
                      "\n"
                      "lixo\n"
                      "021219ac762ede6d aaaaaaaaaaaaaaaa\r\n"
                      "021219ac762ede6d bbbbbbbbbbbbbbbb\n"
                      "00000000000000zz 1\n";
    CHECK(cena_cores_parse(&c, txt) == 3);
    CHECK(cena_cores_ok(&c, 0x0046662713ca5455ULL, 0x1111111111111111ULL) == 1);   // as cores da curada
    CHECK(cena_cores_ok(&c, 0x0046662713ca5455ULL, 0x2222222222222222ULL) == 0);   // outra variante de cor
    CHECK(cena_cores_ok(&c, 0x021219ac762ede6dULL, 0xbbbbbbbbbbbbbbbbULL) == 1);   // mais de uma aceita
    CHECK(cena_cores_ok(&c, 0x021219ac762ede6dULL, 0xaaaaaaaaaaaaaaaaULL) == 1);
    CHECK(cena_cores_ok(&c, 0x021219ac762ede6dULL, 0xccccccccccccccccULL) == 0);
    CHECK(cena_cores_ok(&c, 0x0123456789abcdefULL, 0x5ULL) == 1);                  // sem linha: como antes
    cena_cores_free(&c);
    CHECK(c.n == 0 && cena_cores_ok(&c, 0x0046662713ca5455ULL, 0x2ULL) == 1);
}
int main(void) {
    test_sig_from_name(); test_idx(); test_size_ok(); test_tab(); test_patch(); test_cores();
    printf("%d/%d verificações ok\n", checks - fails, checks);
    return fails ? 1 : 0;
}
