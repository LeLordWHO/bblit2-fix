#include "diag.h"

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
