// I largo (menus da Opção 1): o pacote de letras novas desenha o I com 1 texel a mais; o avanço dele na tabela da fonte
// do jogo sobe junto, para o I ter a mesma folga das outras letras (2 texels; o I original tinha 1)
#include <stddef.h>
#include "glyph_adv.h"

static const unsigned char I_CHARS[4] = { 'I', 'i', 0xCD, 0xED };   // I, i, Í, í (Latin-1)
static const unsigned char I_ORIG[4] = { 4, 4, 6, 6 };

int glyph_widen_i(unsigned char adv[256], int extra) {
    if (extra < 1 || extra > 4) return -1;
    for (int k = 0; k < 4; k++)
        if (adv[I_CHARS[k]] != I_ORIG[k]) return -2;
    for (int k = 0; k < 4; k++) adv[I_CHARS[k]] = (unsigned char)(I_ORIG[k] + extra);
    return 4;
}

int glyph_i_extra(const char *texto) {
    if (!texto || texto[0] < '1' || texto[0] > '4') return 0;
    for (const char *p = texto + 1; *p; p++)
        if (*p != '\r' && *p != '\n' && *p != ' ') return 0;
    return texto[0] - '0';
}
