// avanço do I largo: cc tests/test_glyph_adv.c src/glyph_adv.c
#include <stdio.h>
#include <string.h>
#include "../src/glyph_adv.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FALHOU %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void tabela(unsigned char t[256]) {
    for (int i = 0; i < 256; i++) t[i] = (unsigned char)(i % 16);
    t['I'] = 4; t['i'] = 4; t[0xCD] = 6; t[0xED] = 6; t['N'] = 12; t['E'] = 10;
}

int main(void) {
    unsigned char t[256], o[256];
    tabela(t); memcpy(o, t, 256);
    CHECK(glyph_widen_i(t, 2) == 4);
    CHECK(t['I'] == 6 && t['i'] == 6 && t[0xCD] == 8 && t[0xED] == 8);
    int outras = 0;
    for (int i = 0; i < 256; i++) if (i != 'I' && i != 'i' && i != 0xCD && i != 0xED && t[i] != o[i]) outras++;
    CHECK(outras == 0);
    CHECK(glyph_widen_i(t, 2) == -2);                    // já alargada (ou outra versão do jogo): não soma de novo
    CHECK(t['I'] == 6);
    tabela(t); t[0xED] = 5;
    CHECK(glyph_widen_i(t, 2) == -2 && t['I'] == 4);     // um valor fora do esperado: nada muda
    tabela(t);
    CHECK(glyph_widen_i(t, 0) == -1 && glyph_widen_i(t, 5) == -1 && t['I'] == 4);
    CHECK(glyph_i_extra("2\n") == 2 && glyph_i_extra("1") == 1 && glyph_i_extra("4\r\n") == 4);
    CHECK(glyph_i_extra("") == 0 && glyph_i_extra("x") == 0 && glyph_i_extra("9") == 0 && glyph_i_extra("0") == 0);
    CHECK(glyph_i_extra(NULL) == 0 && glyph_i_extra("22") == 0);
    if (fails) return 1;
    printf("glyph_adv: ok\n");
    return 0;
}
