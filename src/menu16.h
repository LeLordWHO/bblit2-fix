// Menu principal em 16:9 (pacote hd\menu16x9 de tools/hd_menu/menu16x9.py): leitura do layout, imagens BGRA
// pré-multiplicadas de cima para baixo, redução por área, "por cima" e o mapa entre a tela e os itens do jogo.
// Funções puras (sem Windows), testadas em tests/test_menu16.c.
#ifndef MENU16_H
#define MENU16_H

#define M16_ITEMS 8
typedef struct { int x0, y0, x1, y1; } M16_RECT;
typedef struct {
    char name[32];             // nome do item no jogo (como o jogo escreve, cp1252)
    int icon_x, icon_y;        // canto do ícone recortado (pixels do fundo)
    int glow_x, glow_y;        // canto do brilho
    int lbl_x, lbl_y;          // canto do rótulo normal
    int hl_x, hl_y;            // canto do rótulo realçado
    M16_RECT area;             // área que vale clique (ícone + rótulo)
} M16_ITEM;
typedef struct { int w, h, n; M16_ITEM it[M16_ITEMS]; } M16_LAYOUT;

// lê o texto do layout.ini; devolve o número de itens (0 = inválido)
int m16_parse(const char *text, M16_LAYOUT *L);

// imagem BGRA de cima para baixo, cor pré-multiplicada pelo alfa
typedef struct { int w, h; unsigned char *px; } M16_IMG;
// BMP de 32 bits (BI_RGB, de baixo para cima, como o script grava) já na memória -> M16_IMG (malloc); 0 = falhou
int m16_bmp32(const unsigned char *file, long size, M16_IMG *out);
// BMP de 24 ou 32 bits -> M16_IMG opaco (alfa 255); 0 = falhou
int m16_bmp_any(const unsigned char *file, long size, M16_IMG *out);
void m16_free(M16_IMG *im);

// redução/ampliação por área (cada pixel de dst é a média ponderada do pedaço de src que ele cobre)
void m16_scale(const M16_IMG *src, M16_IMG *dst);
// multiplica a cor pela cor (r, g, b): o branco vira essa cor, o escuro continua escuro
void m16_tint(M16_IMG *im, int r, int g, int b);
// src por cima de dst com o canto em (x, y), cortando nas bordas (cor pré-multiplicada)
void m16_over(M16_IMG *dst, const M16_IMG *src, int x, int y);

// item do menu atual do jogo: tipo (+0x6c), visível (+0xac) e nome (+0x2c, terminado em zero)
typedef struct { int type, visible; const char *name; } M16_GITEM;
// o menu do jogo é o do pacote? 1 quando cada item do pacote acha um item do jogo visível, do tipo imagem (4) e com o
// mesmo nome (cada item do jogo serve a um só), e nenhum outro item clicável (tipos 0, 1, 4, 5 e 7) está visível.
// map[i] = índice em g do item i do pacote
int m16_match(const M16_LAYOUT *L, const M16_GITEM *g, int n, int *map);
// vários pacotes (menu principal, Configuração): o primeiro (não NULL) que m16_match aceita, com map dele; -1 = nenhum
int m16_pick(const M16_LAYOUT *const *packs, int np, const M16_GITEM *g, int n, int *map);

// encaixe do fundo (w x h) na janela (W x H) sem cortar: escala e deslocamento
typedef struct { double s; int ox, oy; } M16_FIT;
M16_FIT m16_fit(int w, int h, int W, int H);
// item cuja área contém o ponto (x, y) da janela, ou -1
int m16_hit(const M16_LAYOUT *L, M16_FIT f, int x, int y);
// centro da área do item i na janela
void m16_center(const M16_LAYOUT *L, M16_FIT f, int i, int *x, int *y);
#endif
