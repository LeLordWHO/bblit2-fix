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

void nodepool_movsx_edx(uint8_t out[7], uint32_t addr) {
    out[0] = 0x0f; out[1] = 0xbf; out[2] = 0x15;          // movsx edx, word ptr [disp32]
    for (int i = 0; i < 4; i++) out[3 + i] = (uint8_t)(addr >> (8 * i));
}
