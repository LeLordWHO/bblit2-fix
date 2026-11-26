// Medição dos quadros (ver fx.h).
#include "fx.h"
#include <stdlib.h>

static int cmp_desc(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? 1 : x > y ? -1 : 0;
}
void fx_frame_stats(const float *ms, int n, float *fps_avg, float *fps_low1, int *stalls) {
    *fps_avg = *fps_low1 = 0; *stalls = 0;
    if (!ms || n <= 0) return;
    float *c = malloc(sizeof(float) * (size_t)n);
    if (!c) return;
    double sum = 0; int m = 0;
    for (int i = 0; i < n; i++) {
        if (ms[i] > FX_STALL_MS) { (*stalls)++; continue; }   // parada: fora da conta
        c[m++] = ms[i]; sum += ms[i];
    }
    if (m) {
        qsort(c, (size_t)m, sizeof *c, cmp_desc);
        int k = (m + 99) / 100;                        // 1% dos quadros, ao menos um
        double worst = 0;
        for (int i = 0; i < k; i++) worst += c[i];
        if (sum > 0) *fps_avg = (float)(m * 1000.0 / sum);
        if (worst > 0) *fps_low1 = (float)(k * 1000.0 / worst);
    }
    free(c);
}
