// Tela "Carregar Jogo" em 16:9 (pacote hd\carregar16x9 de tools/hd_menu/carregar16x9.py): leitura do layout, itens
// do jogo, áreas de clique, linhas da lista guardadas e detalhes do texto. Funções puras (sem Windows), testadas em
// tests/test_load16.c.
#ifndef LOAD16_H
#define LOAD16_H
#include "menu16.h"

#define L16_BUTTONS 3            // 0 Voltar, 1 Suprimir, 2 Carregar (nomes do jogo)
#define L16_ROWS 16
typedef struct {
    int w, h;
    M16_RECT panel;
    int row_x, row_end, row_y, row_pitch, row_n, row_cap;   // [linhas]: texto, fim do texto, centro e distância
    int bar_x, bar_y, carrot_x, carrot_y;                   // cantos da faixa e da cenoura na 1ª linha
    int title_x, title_y, up_x, up_y, down_x, down_y;
    struct { char name[32]; int icon_x, icon_y, glow_x, glow_y, lbl_x, lbl_y, hl_x, hl_y, off_x, off_y; M16_RECT area; } b[L16_BUTTONS];
} L16_LAYOUT;
// texto do layout.ini -> L; 1 = layout completo
int l16_parse(const char *text, L16_LAYOUT *L);

// item do menu atual do jogo: tipo (+0x6c), ativo (+0xac), y do retângulo (+0x74) e nome (+0x2c)
typedef struct { int type, visible, y; const char *name; } L16_GITEM;
// a tela é a de carregar? 1 quando há uma lista (tipo 7) visível, "Voltar" e "Carregar" (imagem, 4) visíveis, um
// "Suprimir" (0, ativo ou não) e, fora eles, só as duas setas da lista (imagem visível); nenhum outro clicável (0, 1,
// 4, 5, 7) visível. map[k] = índice em g do botão k, *list = da lista, arrows[0] = seta de cima, arrows[1] = de baixo
int l16_match(const L16_LAYOUT *L, const L16_GITEM *g, int n, int *map, int *list, int *arrows);

enum { L16_NONE = 0, L16_ROW, L16_UP, L16_DOWN, L16_BUTTON };
// o que está sob o ponto (x, y) da janela; idx = linha (0 = a de cima do painel) ou botão. sw, sh = tamanho das
// setas em pixels do fundo
int l16_hit(const L16_LAYOUT *L, M16_FIT f, int sw, int sh, int x, int y, int *idx);
// linha r do painel na janela (largura do painel, altura de uma linha)
void l16_row_rect(const L16_LAYOUT *L, M16_FIT f, int r, M16_RECT *out);

// linhas que o jogo escreveu, pela posição no painel. O jogo reescreve todas quando a lista rola ou muda de tamanho
typedef struct { char text[L16_ROWS][96]; unsigned char has[L16_ROWS]; int top, count; } L16_ROWSET;
// linha visível r escrita pelo jogo (n = tamanho do texto, -1 = até o zero); top e count são os da lista nessa hora
void l16_rows_set(L16_ROWSET *s, int top, int count, int r, const char *text, int n);
// antes de desenhar: se a lista rolou ou mudou de tamanho e o jogo ainda não reescreveu, nada do que estava vale;
// linhas além do fim da lista somem
void l16_rows_view(L16_ROWSET *s, int top, int count, int visible);

// controle na lista: na linha row (índice na lista) andando dy (-1 cima, 1 baixo), com a de cima em top, vis linhas à
// vista e count jogos: -1 = clicar a seta de cima, 1 = a de baixo (a lista rola), 0 = só andar
int l16_scroll_dir(int row, int top, int vis, int count, int dy);
int l16_split_pct(const char *s);              // início do "NN%" depois da última ", ", ou -1
double l16_text_scale(int text_w, int avail_w);   // 1, ou menos para o texto caber
#endif
