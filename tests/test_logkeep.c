#include "../src/logkeep.h"
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void test_name(void) {
    char b[64];
    lk_name(b, sizeof b, 2026, 11, 27, 8, 5, 9);
    CHECK(strcmp(b, "bblit2fix_20261127_080509.log") == 0);
    lk_name(b, 12, 2026, 11, 27, 8, 5, 9);                          // corta sem passar do tamanho
    CHECK(strlen(b) == 11);
}

static void test_old(void) {
    const char *nm[] = { "bblit2fix_20261127_080509.log", "bblit2fix_20261126_221000.log", "outro.txt",
                         "bblit2fix_20261127_090000.log", "bblit2fix.log", "bblit2fix_2026112_090000.log",
                         "bblit2fix_20261125_120000.log" };
    int o[8];
    CHECK(lk_old(nm, 7, 2, o) == 2 && o[0] == 6 && o[1] == 1);      // ficam os 2 mais novos (0 e 3)
    CHECK(lk_old(nm, 7, 4, o) == 0);
    CHECK(lk_old(nm, 7, 0, o) == 4 && o[0] == 6 && o[3] == 3);      // 0: todos os guardados, nenhum de outro formato
}

int main(void) {
    test_name(); test_old();
    printf("%d/%d verificações ok\n", checks - fails, checks);
    return fails != 0;
}
