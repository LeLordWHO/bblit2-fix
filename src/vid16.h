// Tela "Vídeo" em 16:9 (pacote hd\video16x9 de tools/hd_menu/video16x9.py): leitura do layout, reconhecimento da
// tela, estado de cada linha (marcada, desmarcada, apagada), nome das resoluções em glifos, o que está sob o mouse e a
// barra do Brilho. Funções puras (sem Windows), testadas em tests/test_vid16.c.
#ifndef VID16_H
#define VID16_H
#include "menu16.h"

#define V16_RES 6                         // linhas da Resolução: as 5 do jogo (0..4) e a do monitor (5)
#define V16_GAME_RES 5
#define V16_OPTS 5                        // Com Placa 3D, Sem Placa 3D, Baixo, Médio, Alto
#define V16_GLYPHS 11                     // 0..9 e x

typedef struct {
    char name[32];                        // nome do item no jogo (cp1252); vazio na linha do monitor
    int box_x, box_y;                     // canto da caixinha
    int text_x, text_y;                   // resolução: pena (esquerda) e topo das maiúsculas; opção: canto da imagem
    M16_RECT area;                        // caixa que vale o mouse (caixinha + nome)
} V16_ROW;
typedef struct {
    int w, h;
    V16_ROW res[V16_RES], opt[V16_OPTS];
    struct {                              // glifos lado a lado numa faixa (glifos*.bmp)
        char chars[V16_GLYPHS + 1];
        int x[V16_GLYPHS], w[V16_GLYPHS], adv[V16_GLYPHS];
        int space;                        // avanço do espaço
        int pen_dx, cap_dy;               // pena e topo das maiúsculas dentro de cada glifo
    } gl;
    struct { char name[32]; int x0, x1, strip_x, strip_y, knob_y; M16_RECT area, minus, plus; } bar;
    struct { char name[32]; int icon_x, icon_y, glow_x, glow_y, lbl_x, lbl_y, hl_x, hl_y; M16_RECT area; } back;
} V16_LAYOUT;
// texto do layout.ini -> L; 1 = layout completo
int v16_parse(const char *text, V16_LAYOUT *L);

// item do menu atual: tipo (+0x6c), visível (+0xac), marcado (+0xa8), índice do item que +0xE8 aponta (-1 = nenhum),
// passo (+0xEC) e nome (+0x2c)
typedef struct { int type, visible, checked, link, step; const char *name; } V16_GITEM;
// índices em g das peças da tela
typedef struct { int res[V16_GAME_RES], opt[V16_OPTS], bar, minus, plus, back; } V16_SCREEN;
// a tela é a de Vídeo? as 5 resoluções (tipo 1, pelo nome, visíveis ou não), as 5 opções (tipo 1, visíveis), a barra
// (tipo 2) com um "-" (passo -1) e um "+" (passo +1) tipo 0 ligados a ela, e o Voltar (tipo 4) visíveis; nenhum outro
// clicável (0, 1, 2, 4, 5, 7) visível
int v16_match(const V16_LAYOUT *L, const V16_GITEM *g, int n, V16_SCREEN *S);

// estado da linha de resolução k: 2 = marcada, 1 = desmarcada, 0 = apagada (o jogo esconde), 3 = apagada e marcada,
// -1 = não aparece. 0..4: pelo item do jogo (checked = o item marcado); 5 (monitor): marcada quando o jogo está em
// nat_w x nat_h e nenhuma resolução do jogo está marcada (checked = alguma está: o jogo grava a dela um pouco depois do
// clique); não aparece sem resolução do monitor ou quando a largura dela é a de uma das cinco do jogo (o jogo marca pela
// largura)
int v16_res_state(int k, int visible, int checked, int cur_w, int cur_h, int nat_w, int nat_h);
// 1 = a linha do monitor aparece (mesma regra de v16_res_state)
int v16_native_ok(int nat_w, int nat_h);
// nome da linha k ("640 x 480"; a 5 com a resolução do monitor); devolve o comprimento (0 = sem nome)
int v16_res_text(int k, int nat_w, int nat_h, char *buf, int n);
// glifos de text: idx[i] = glifo, x[i] = deslocamento da pena; espaço só avança. Devolve quantos (-1 = letra sem
// glifo); *width = avanço total
int v16_glyphs(const V16_LAYOUT *L, const char *text, int *idx, int *x, int max, int *width);

enum { V16_NONE = 0, V16_RES_ROW, V16_OPT_ROW, V16_BAR, V16_MINUS, V16_PLUS, V16_BACK };
// o que está sob o ponto (x, y) da janela; *k = a linha (RES_ROW, OPT_ROW)
int v16_hit(const V16_LAYOUT *L, M16_FIT f, int x, int y, int *k);

// barra do Brilho (como no Som): largura visível da faixa cheia a partir de strip_x e centro do puxador, valor v em 0..1
int v16_fill_px(const V16_LAYOUT *L, float v);
int v16_knob_cx(const V16_LAYOUT *L, float v);

// Brilho do jogo (double em 0x63a060): a barra (float em +0xF0 do item, 0..1) volta para o valor como
// barra * 1.75 + 0.25 (0x41aed8, no fim da rotina da barra 0x41ac60, que antes limita a barra a 0..1). A ida original
// (0x418cf9) é valor * 0.5, que não desfaz a volta: a cada vez que a tela de Vídeo abre, o valor anda 12,5% em direção
// a 2,0. O mod troca a ida pela inversa da volta (stub _bbfix_brilho_ida em bbfix.c, com estas mesmas constantes).
#define V16_BRILHO_BASE 0.25
#define V16_BRILHO_ESCALA 1.75
float v16_brilho_barra(double valor);                 // ida corrigida: (valor - 0.25) / 1.75
double v16_brilho_valor(float barra);                 // a volta do jogo: barra * 1.75 + 0.25
#endif
