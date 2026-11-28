#include "diag.h"
#include <stddef.h>

int diag_stall_report(int s) {
    if (s == 4 || s == 8 || s == 16 || s == 30) return 1;
    return s >= 60 && s % 60 == 0;
}

int diag_ret_addrs(const uint32_t *stk, int n, int (*is_code)(uint32_t, void *), void *ctx, uint32_t *out, int max) {
    int k = 0;
    if (!stk || !is_code || !out) return 0;
    for (int i = 0; i < n && k < max; i++)
        if (stk[i] >= 0x10000 && is_code(stk[i], ctx)) out[k++] = stk[i];
    return k;
}

int diag_pool_used(const uint8_t *base, int count, int stride, int flag_off) {
    if (!base || count <= 0 || stride <= 0) return -1;
    int used = 0;
    for (int i = 0; i < count; i++) {
        const uint8_t *e = base + (size_t)i * stride + flag_off;
        if (!(e[0] & 1)) used++;                      // bit 0 ligado = livre
    }
    return used;
}
