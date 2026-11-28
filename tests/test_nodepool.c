#include <stdio.h>
#include <string.h>
#include "../src/nodepool.h"
#include "../src/diag.h"
static int ok, bad;
#define CHECK(c) do { if (c) ok++; else { bad++; printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)
// cópia do laço de 0x460970: test byte [e+4], 1 / jne achou
static int first_free(const uint8_t *base, int count) {
    for (int i = 0; i < count; i++) if (base[i * NODEPOOL_STRIDE + 4] & 1) return i;
    return -1;
}
int main(void) {
    CHECK(nodepool_target(605) == NODEPOOL_MAX);         // VICA01: 600 + 5
    CHECK(nodepool_target(1) == NODEPOOL_MAX);
    CHECK(nodepool_target(NODEPOOL_MAX) == NODEPOOL_MAX);
    CHECK(nodepool_target(0) == 0);                      // fase sem pool: não troca
    CHECK(nodepool_target(-3) == -3);

    static uint8_t buf[NODEPOOL_STRIDE * 4];
    memset(buf, 0xAA, sizeof buf);
    nodepool_init(buf, 3, NODEPOOL_STRIDE);
    for (int i = 0; i < 3; i++) {
        const uint8_t *e = buf + i * NODEPOOL_STRIDE; int zeros = 1;
        for (int k = 0; k < NODEPOOL_STRIDE; k++) {
            int is_flag = k >= 4 && k < 8;                         // dword +4 é conferido abaixo
            if (!is_flag && e[k] != 0) zeros = 0;
        }
        CHECK(zeros);
        CHECK(e[4] == 1 && e[5] == 0 && e[6] == 0 && e[7] == 0);   // dword +4 = 1, como 0x460880
    }
    CHECK(buf[NODEPOOL_STRIDE * 3] == 0xAA && buf[sizeof buf - 1] == 0xAA);   // não passa do fim
    CHECK(diag_pool_used(buf, 3, NODEPOOL_STRIDE, 4) == 0);                     // tudo livre para o alocador
    nodepool_init(NULL, 3, NODEPOOL_STRIDE);                                    // não quebra
    nodepool_init(buf, 0, NODEPOOL_STRIDE);
    CHECK(buf[0] == 0);

    // o alocador do jogo (0x460970) entrega a primeira entrada livre a partir da base: com o pool maior, enquanto o uso
    // cabe no da fase, ele entrega exatamente as mesmas posições; só onde o original devolveria 0 (e travaria) há nó
    static uint8_t orig[NODEPOOL_STRIDE * 605], big[NODEPOOL_STRIDE * 700];
    nodepool_init(orig, 605, NODEPOOL_STRIDE); nodepool_init(big, 700, NODEPOOL_STRIDE);
    for (int i = 0; i < 100; i++) { orig[i * NODEPOOL_STRIDE + 4] = 0; big[i * NODEPOOL_STRIDE + 4] = 0; }
    CHECK(first_free(orig, 605) == 100 && first_free(big, 700) == 100);
    for (int i = 0; i < 605; i++) { orig[i * NODEPOOL_STRIDE + 4] = 0; big[i * NODEPOOL_STRIDE + 4] = 0; }
    CHECK(first_free(orig, 605) == -1);                    // o original travaria aqui
    CHECK(first_free(big, 700) == 605);

    printf("%d/%d verificações ok\n", ok, ok + bad);
    return bad != 0;
}
