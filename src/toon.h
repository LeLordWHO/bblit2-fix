// Contorno de desenho animado (Projeto A, etapa A3). Puro: sem OpenGL nem Windows.
// A partir da lista de comandos gravada de um quadro (glrec), separa os triângulos 3D que entram no pré-passe
// (máscara "é objeto" + profundidade) e define a regra da borda que o shader do mod aplica.
#ifndef TOON_H
#define TOON_H

#include "glrec.h"

// de onde veio cada vértice do pool (gravado em d[4] do GR_VERTEX)
enum { TOON_CLS_NONE, TOON_CLS_BLOCK,   // cenário (0x405470)
       TOON_CLS_MESH1,                  // peças por 0x464721 (sombras redondas): fora do contorno
       TOON_CLS_MESH2, TOON_CLS_MESH3, TOON_CLS_MESH4,   // peças por 0x469b16, 0x463f62, 0x469ad5: objetos
       TOON_CLS_SPRITE, TOON_CLS_N };

#define TOON_FAR 65536.0f          // distância máxima (glOrtho do jogo: perto 0, longe 65536)
#define TOON_SOLID_ALPHA 0.9f      // abaixo disso (vértice ou textura) é transparente: fora do pré-passe
#define TOON_REL_JUMP 0.06f        // salto de profundidade relativo que vira linha interna
#define TOON_ABS_JUMP 30.0f        // salto mínimo, em unidades do mundo

int toon_is_object(int cls);

typedef struct {
    float p[3][3];     // x, y, z de cada vértice (como no glVertex do jogo)
    float tc[3][3];    // s, t, q
    unsigned tex;      // textura 2D ligada (0 = texturas desligadas)
    unsigned char obj; // 1 = objeto (os três vértices são peças de objeto)
    unsigned char cut; // 1 = teste de alfa ligado (recorte: o pré-passe descarta o transparente da textura)
    int vp, ortho;     // índice do último GR_VIEWPORT / GR_ORTHO antes do triângulo (-1 = nenhum)
} TOON_TRI;

// posições e coordenadas de textura de outro lugar (quadro interpolado); NULL = os valores gravados
typedef struct {
    void (*pos)(void *u, int vi, float p[3]);
    void (*tc)(void *u, int ti, float z, double t[4]);
    void *u;
} TOON_SRC;

// triângulos de GL_TRIANGLES com os três vértices de cenário ou de objeto, fora z == 0 e fora os transparentes
// (mistura ligada com alfa do vértice < TOON_SOLID_ALPHA ou aditiva); para no glClear só da profundidade, que separa
// a lista principal da do HUD; com mistura ligada, cut = 1 (o pré-passe descarta o transparente da textura);
// devolve quantos escreveu (no máximo cap)
int toon_collect(const GR_CMD *cmd, int n, const TOON_SRC *src, TOON_TRI *out, int cap);

// raio da borda em pixels do alvo: espessura da tela (1 a 6) vezes o supersampling
int toon_radius(int width_px, int S);

// referência da regra da borda do shader: 1 = o pixel (x, y) é traço. mask 1 = objeto; dist = distância (TOON_FAR =
// vazio, céu); 16 amostras (8 direções em 2 anéis, raio r e r/2). Amostra fora de rect (x0, y0, x1, y1, fim
// exclusivo; a viewport do pixel) não conta: sem traço na borda da tela nem na divisa da tela dividida. NULL = grade toda
int toon_edge_ref(const unsigned char *mask, const float *dist, int w, int h, int x, int y, int r, const int rect[4]);

#endif
