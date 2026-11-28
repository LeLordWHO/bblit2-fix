// Tela "Som" em 16:9 (pacote hd\som16x9 de tools/hd_menu/som16x9.py): leitura do layout, reconhecimento da tela,
// largura do cheio de cada barra, ponto do puxador, o que está sob o mouse e qual barra acende. Funções puras (sem
// Windows), testadas em tests/test_som16.c.
#ifndef SOM16_H
#define SOM16_H
#include "menu16.h"

typedef struct {
    int w, h;
    struct {
        char name[32];                    // nome da barra no jogo (cp1252)
        int x0, x1;                       // começo e fim do miolo: volume 0 e 1
        int strip_x, strip_y;             // canto da faixa cheia (cheia.bmp) e da vazia já no fundo
        int knob_y;                       // topo do puxador
        M16_RECT area, minus, plus;       // caixas da barra, do "–" e do "+" (pixels do fundo)
    } bar[2];
    struct { char name[32]; int icon_x, icon_y, glow_x, glow_y, lbl_x, lbl_y, hl_x, hl_y; M16_RECT area; } back;
} S16_LAYOUT;
// texto do layout.ini -> L; 1 = layout completo
int s16_parse(const char *text, S16_LAYOUT *L);

// item do menu atual: tipo (+0x6c), visível (+0xac), índice do item que +0xE8 aponta (-1 = nenhum), passo (+0xEC) e
// nome (+0x2c)
typedef struct { int type, visible, link, step; const char *name; } S16_GITEM;
// a tela é a de Som? as duas barras (tipo 2, nomes do pacote) visíveis, cada uma com um "-" (passo -1) e um "+"
// (passo +1) tipo 0 visíveis ligados a ela, e o "Voltar" (tipo 4) visível; nenhum outro clicável (0, 1, 2, 4, 5, 7)
// visível. bar, minus, plus, back = índices em g
int s16_match(const S16_LAYOUT *L, const S16_GITEM *g, int n, int bar[2], int minus[2], int plus[2], int *back);

// largura visível da faixa cheia da barra k a partir de strip_x, para o volume v (preso em 0..1; NaN = 0)
int s16_fill_px(const S16_LAYOUT *L, int k, float v);
// centro do puxador da barra k
int s16_knob_cx(const S16_LAYOUT *L, int k, float v);

enum { S16_NONE = 0, S16_BAR, S16_MINUS, S16_PLUS, S16_BACK };
// o que está sob o ponto (x, y) da janela; *k = a barra (para BAR, MINUS e PLUS)
int s16_hit(const S16_LAYOUT *L, M16_FIT f, int x, int y, int *k);
// barra cujo puxador acende: a do item sob o ponteiro do jogo (a barra, o "-" ou o "+" dela); -1 = nenhuma
int s16_lit_bar(const int bar[2], const int minus[2], const int plus[2], int hover);
#endif
