#include "logkeep.h"
#include <stdio.h>
#include <string.h>

void lk_name(char *out, size_t n, int y, int mo, int d, int h, int mi, int s) {
    if (n) snprintf(out, n, "bblit2fix_%04d%02d%02d_%02d%02d%02d.log", y, mo, d, h, mi, s);
}

static int is_kept(const char *s) {                    // bblit2fix_AAAAMMDD_HHMMSS.log
    if (strlen(s) != 29 || strncmp(s, "bblit2fix_", 10) || strcmp(s + 25, ".log") || s[18] != '_') return 0;
    for (int i = 10; i < 25; i++) if (i != 18 && (s[i] < '0' || s[i] > '9')) return 0;
    return 1;
}

int lk_old(const char *const *names, int n, int keep, int *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {                      // inserção em ordem de nome (= de data), do mais velho ao mais novo
        if (!is_kept(names[i])) continue;
        int j = m++;
        while (j > 0 && strcmp(names[out[j - 1]], names[i]) > 0) { out[j] = out[j - 1]; j--; }
        out[j] = i;
    }
    if (keep < 0) keep = 0;
    return m > keep ? m - keep : 0;
}
