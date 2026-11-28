#include "nodepool.h"
#include <string.h>

int nodepool_target(int count) {
    return count > 0 ? NODEPOOL_MAX : count;
}

void nodepool_init(uint8_t *base, int count, int stride) {
    if (!base || count <= 0 || stride < 8) return;
    for (int i = 0; i < count; i++) {
        uint8_t *e = base + (size_t)i * stride;
        memset(e, 0, (size_t)stride);
        e[4] = 1;
    }
}
