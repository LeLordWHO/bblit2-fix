// I largo (menus da Opção 1): o pacote de letras novas desenha o I com 1 texel a mais; o avanço dele na tabela da fonte
// do jogo sobe junto, para o I ter a mesma folga das outras letras (2 texels; o I original tinha 1)
#include <stddef.h>
#include "glyph_adv.h"

// I, i, Í, í, ì, î, ï (Latin-1); Ì, Î e Ï maiúsculos têm avanço 0 no jogo (sem desenho) e ficam como estão
#define I_N 7
static const unsigned char I_CHARS[I_N] = { 'I', 'i', 0xCD, 0xED, 0xEC, 0xEE, 0xEF };
static const unsigned char I_ORIG[I_N] = { 4, 4, 6, 6, 6, 6, 6 };

int glyph_widen_i(unsigned char adv[256], int extra) {
    if (extra < 1 || extra > 4) return -1;
    for (int k = 0; k < I_N; k++)
        if (adv[I_CHARS[k]] != I_ORIG[k]) return -2;
    for (int k = 0; k < I_N; k++) adv[I_CHARS[k]] = (unsigned char)(I_ORIG[k] + extra);
    return I_N;
}

int glyph_wide_i_ready(int hd_tex, int hud_hd, int hud_dir, int has_i_small, int has_i_big) {
    return hd_tex && hud_hd && hud_dir && has_i_small && has_i_big;
}

int glyph_i_extra(const char *texto) {
    if (!texto || texto[0] < '1' || texto[0] > '4') return 0;
    for (const char *p = texto + 1; *p; p++)
        if (*p != '\r' && *p != '\n' && *p != ' ') return 0;
    return texto[0] - '0';
}
