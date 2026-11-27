// Tela "Controles" em 16:9 (pacote hd\controles16x9 de tools/hd_menu/controles16x9.py): leitura do layout,
// reconhecimento das três telas (Jogador 1 e 2 no teclado, joystick), textos que o jogo escreve (nome, tecla ou
// aviso), teclas por linha, linha esperando a tecla nova, estado das opções e o que está sob o mouse. Funções puras
// (sem Windows), testadas em tests/test_ctl16.c.
#ifndef CTL16_H
#define CTL16_H
#include "menu16.h"

#define C16_ACTIONS 13           // Correr ... Câmera para a direita, na ordem das vagas do painel
#define C16_OPTS 4               // Jogador 1, Jogador 2, Teclado, Joystick
typedef struct {
    int w, h;
    int name_x, key_end, key_x0, row_y, row_pitch, key_cap;          // [linhas]: nomes, fim e início das teclas,
    int band_x0, band_x1, band_h;                                    // centro da vaga 0, passo, letra da tecla, faixa
    char act[C16_ACTIONS][32]; int act_dx[C16_ACTIONS], act_dy[C16_ACTIONS];   // [acaoN]: nome e canto da imagem
    char label[2][32]; int label_x[2], label_y[2];                   // [rotuloN]                  (de name_x, centro)
    struct { char name[32]; int box_x, box_y, txt_x, txt_y; M16_RECT area; } opt[C16_OPTS];   // [opcaoN]
    int warn_cx, warn_cy, warn_cap, warn_w;                          // [aviso]
    struct { char name[32]; int icon_x, icon_y, glow_x, glow_y, lbl_x, lbl_y, hl_x, hl_y; M16_RECT area; } back;
} C16_LAYOUT;
// texto do layout.ini -> L; 1 = layout completo
int c16_parse(const char *text, C16_LAYOUT *L);

// item do menu atual: tipo (+0x6c), ativo (+0xac), retângulo (+0x70..+0x7c) e nome (+0x2c)
typedef struct { int type, visible, x, y, w, h; const char *name; } C16_GITEM;
// row[s] = índice em g do item da vaga s; act[s] = ação (0..12) da vaga s
typedef struct { int nrows; int row[C16_ACTIONS]; int act[C16_ACTIONS]; int opt[C16_OPTS]; int label[2]; int back; } C16_SCREEN;
// a tela é uma das de Controles? as 13 ações tipo 5 (teclado) ou as 9 de "Saltar" em diante (joystick), as 4 opções
// tipo 1, os 2 rótulos tipo 3 e o Voltar tipo 4 visível; nenhum outro clicável visível (0, 1, 2, 4, 5, 7)
int c16_match(const C16_LAYOUT *L, const C16_GITEM *g, int n, C16_SCREEN *S);

// opção k (0 Jogador 1, 1 Jogador 2, 2 Teclado, 3 Joystick) no menu do jogo: 2 = marcada, 1 = desmarcada, 0 = apagada
// (o jogo não deixa escolher). Menu 2 = Jogador 1 + Teclado, 5 = Jogador 2 + Teclado, 6 = Jogador 1 + Joystick
int c16_opt_state(int menu, int k, int visible);

// teclas que o jogo escreveu em cada vaga (partes por x: "Q", "+", "W") e o aviso de espera
#define C16_PARTS 4
typedef struct {
    int menu;
    char part[C16_ACTIONS][C16_PARTS][24]; int part_x[C16_ACTIONS][C16_PARTS], nparts[C16_ACTIONS];
    unsigned color[C16_ACTIONS];
    char warn[96];
} C16_KEYS;
// menu atual: se mudou, nada do anterior vale
void c16_keys_menu(C16_KEYS *K, int menu);
// menu do jogo agora (índice em 0x63972c): 1 nas três telas de Controles; sair delas esquece as teclas e o aviso
int c16_menu(C16_KEYS *K, int menu);
enum { C16_T_NONE = 0, C16_T_NAME, C16_T_KEY, C16_T_WARN };
// texto t (n letras; -1 = até o zero) escrito pelo jogo em x0..x1, a partir de y0 (pixels do jogo): nome ou tecla de
// uma vaga (*slot), aviso, ou nada disso
int c16_classify(const C16_GITEM *g, const C16_SCREEN *S, int x0, int y0, int x1, const char *t, int n, int *slot);
// guarda o texto: o nome zera as teclas da vaga; a tecla troca a parte do mesmo x ou entra em ordem; o aviso é guardado
void c16_keys_put(C16_KEYS *K, int slot, int kind, int x0, const char *t, int n, unsigned color);
// tecla da vaga, partes unidas por espaço; devolve o tamanho (0 = sem tecla)
int c16_key_text(const C16_KEYS *K, int slot, char *out, int cap);
// cor (GetTextColor) da tecla que espera a nova, medida no jogo; as outras: normal ffffff, sob o mouse ff0020,
// apagada a0a0a0, o "+" 48b0f7
#define C16_WAIT_COLOR 0xff4080u
// vaga esperando a tecla nova: a única com a tecla na cor de espera, entre as linhas que se clicam (bit s de on);
// -1 = nenhuma
int c16_waiting(const C16_KEYS *K, int nrows, unsigned on);
// escala da letra para a tecla de largura text_w caber em avail_w
int c16_key_fit(int text_w, int avail_w, double *scale);

enum { C16_NONE = 0, C16_ROW, C16_OPT, C16_BACK };
// o que está sob o ponto (x, y) da janela; idx = vaga (só com ação) ou opção
int c16_hit(const C16_LAYOUT *L, const C16_SCREEN *S, M16_FIT f, int x, int y, int *idx);
// faixa da vaga na janela
void c16_row_rect(const C16_LAYOUT *L, M16_FIT f, int slot, M16_RECT *out);
#endif
