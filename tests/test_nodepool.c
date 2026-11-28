#include <stdio.h>
#include <string.h>
#include "../src/nodepool.h"
#include "../src/diag.h"
static int ok, bad;
#define CHECK(c) do { if (c) ok++; else { bad++; printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)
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
        for (int k = 0; k < NODEPOOL_STRIDE; k++) if (k < 4 || k >= 8 ? e[k] != 0 : 0) zeros = 0;
        CHECK(zeros);
        CHECK(e[4] == 1 && e[5] == 0 && e[6] == 0 && e[7] == 0);   // dword +4 = 1, como 0x460880
    }
    CHECK(buf[NODEPOOL_STRIDE * 3] == 0xAA && buf[sizeof buf - 1] == 0xAA);   // não passa do fim
    CHECK(diag_pool_used(buf, 3, NODEPOOL_STRIDE, 4) == 0);                     // tudo livre para o alocador
    nodepool_init(NULL, 3, NODEPOOL_STRIDE);                                    // não quebra
    nodepool_init(buf, 0, NODEPOOL_STRIDE);
    CHECK(buf[0] == 0);

    printf("%d/%d verificações ok\n", ok, ok + bad);
    return bad != 0;
}
