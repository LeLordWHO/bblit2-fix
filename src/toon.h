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

// ---------------------------------------------------------------- volume (etapa A4)
// Espaço de vista: x para a direita, y para cima, z para a câmera (câmera na origem olhando para -z).
// Ponto do pool (X, Y de tela, z) -> vista (X·D/K, Y·D/K, z), com D = ip_div(z) e K = [0x639eb4].
void toon_view(float X, float Y, float z, float K, float out[3]);

// espaço de trabalho das normais (alocado uma vez): pontos e arestas em mapas de endereçamento aberto, triângulos e
// peças (grupos de triângulos ligados por arestas comuns)
typedef struct {
    int pcap, ecap, tcap;      // pcap e ecap: potências de 2
    unsigned gen;              // geração atual dos mapas (evita limpar a cada quadro)
    int pused;                 // pontos no mapa nesta geração
    unsigned *pkey, *pgen;     // pcap·3 (u[0..2] do vértice: ponteiro do pool, nó, chave), pcap
    float *pacc;               // pcap·4: soma das normais das faces (peso: área) e soma dos pesos
    unsigned *ekey, *egen;     // ecap·2 (ponto menor, ponto maior), ecap
    int *eref;                 // ecap·2: primeira face·3 + aresta, e (sentido << 8 | quantas faces)
    int *tpt, *tcmd, *tadj;    // tcap·3: pontos, comandos e vizinho de cada aresta (face·2 + sentido igual, -1 = nenhum)
    float *tn, *tc;            // tcap·3: normal da face (produto vetorial, 2·área) e centro
    int *tcomp, *queue;        // tcap: peça de cada face; fila da busca
    unsigned char *tflip;      // tcap: face invertida para concordar com as vizinhas
} TOON_NWORK;
// 1 = alocado (points e tris arredondados para cima); 0 = sem memória (nada alocado)
int toon_nwork_init(TOON_NWORK *w, int points, int tris);
void toon_nwork_free(TOON_NWORK *w);

// normal unitária de cada GR_VERTEX de objeto dentro de um triângulo (mesmas regras de toon_collect: GL_TRIANGLES,
// para no glClear só da profundidade, fora z == 0, atrás da câmera (z > -2), aditivo ou transparente); o resto fica
// zerado. As faces de cada peça são postas no mesmo sentido pelas arestas comuns e somadas por ponto (u[0..2]) com
// peso de área; cada canto recebe essa média do lado da sua face que a câmera vê. Assim o ponto do contorno fica de
// lado (o brilho na borda aparece) e uma peça aberta vista por dentro é iluminada por dentro. Ponto cuja média se anula
// ou que não coube no espaço de trabalho (mapa de pontos até 3/4 cheio): sem normal. Devolve quantos vértices
// ganharam normal. src->pos (se houver) dá as posições do quadro.
int toon_normals(const GR_CMD *cmd, int n, const TOON_SRC *src, float K, float (*nrm)[3], TOON_NWORK *w);

// luz fixa em relação à câmera (unitária): de cima e da esquerda, uns 45° (metade do personagem fica do lado escuro)
extern const float toon_light_side[3];
// cor sombreada: meio = 0.5 + 0.5·dot(n, L); s = 1 - volume·0.7·(1 - meio); borda = rim·(1 - clamp(dot(n, v)))³ só do
// lado da sombra (inteira com meio <= 0.4, some com meio >= 0.6); cor = c·s + (1 - c·s)·borda·0.5, cortada entre 0 e 1.
// L unitária; volume e rim de 0 a 1; v = direção do ponto para a câmera
void toon_shade(const float c[3], const float n[3], const float v[3], const float L[3], float volume, float rim, float out[3]);

// ---------------------------------------------------------------- sombras de contato (etapa A5)
// câmera de um alvo: viewport em pixels do alvo, glOrtho (esquerda, direita, baixo, cima), K e o plano de longe
typedef struct { float vx, vy, vw, vh, l, r, b, t, K, zfar; } TOON_CAM;
// ponto de vista do centro de pixel (fx, fy) com profundidade depth01: D = depth01·zfar, (sx, sy) do glOrtho,
// out = (sx·D/K, sy·D/K, -D)
void toon_cam_view(const TOON_CAM *c, float fx, float fy, float depth01, float out[3]);
// raio R (unidades do mundo) a distância D, em pixels do alvo, cortado entre 1,5 e 48
float toon_ao_radius_px(const TOON_CAM *c, float R, float D);
// referência do shader das sombras de contato: oclusão (0 a 1) no pixel (x, y) de uma grade de profundidades (1 = céu).
// Normal pela profundidade dos vizinhos (em cada eixo, o lado mais parecido), 12 amostras numa espiral de 3 voltas
// (ângulo inicial rot·π/8); amostra fora da viewport, no céu ou mais longe que R não conta; termo =
// max(0, dot(v/|v|, n) - sen 50°)/(1 - sen 50°)·2,2·(1 - (|v|/R)²) (dobras de até ~45° do terreno não escurecem; o
// canto de parede como antes); oclusão = min(1, 1,5·2·soma/12·toon_ao_fade(D))
float toon_ao_ref(const float *depth01, int w, int h, int x, int y, const TOON_CAM *c, float R, int rot);
// sombras de contato só perto: inteiras até TOON_AO_FAR0, somem em linha reta até TOON_AO_FAR1 (distância D).
// O fundo do cenário (o "céu" de Granwich, a ~20000) tem dobras côncavas de verdade que ficavam riscadas.
#define TOON_AO_FAR0 10000.0   // sem sufixo: o shader usa o mesmo texto (bbfix.c)
#define TOON_AO_FAR1 16000.0
float toon_ao_fade(float D);
// distância D de um vértice do jogo pelo z gravado (regra do ip_div): z >= 0 -> z + 1; senão -z
float toon_pre_dist(float z);
// profundidade (0 a 1) que o pré-passe grava no ponto de pesos baricêntricos w (soma 1) de um triângulo com as
// distâncias D[3] nos cantos: 1/D em linha reta na tela (o certo na perspectiva), D = 1/(w0/D0 + w1/D1 + w2/D2);
// resultado D/zfar, cortado em 0 a 1. O vertex shader do pré-passe passa 1/D e o fragment shader inverte.
float toon_pre_depth01(const float D[3], const float w[3], float zfar);
// zfar que o pré-passe usa: (longe - perto) do glOrtho quando as sombras de contato estão ligadas (ao_on) e há
// glOrtho com profundidade; 0 nos outros casos = a profundidade do próprio GL (em linha reta, como o jogo), que o
// traço do contorno usa como antes (com a certa, o chão atrás dos pés chegava perto e o traço sumia ali).
float toon_pre_zfar(int ao_on, int has_ortho, double znear, double zfar);

// ---------------------------------------------------------------- luz da cena (0.15, etapa 2)
// referência dos shaders da luz rebatida (passe das sombras de contato + composição 2×)
// cor rebatida: acc = soma de peso·cor das amostras que a superfície enxerga, ws = soma dos pesos, n = amostras.
// Proporção r:g:b de acc (soma 1), puxada para o neutro (1/3 cada) conforme a quantidade min(1, 12·ws/n) e o quanto
// a cor de quem recebe (self, rgb; NULL = cinza) difere dela: mesma proporção (grama na grama) = neutro.
// sem peso ou sem cor: neutro
void toon_bounce_chroma(const float acc[3], float ws, int n, const float self[3], float out[3]);
// fator final sobre a cor do jogo: (1 − contact·occ) × mix(1, 3·chroma, bounce), cada canal entre 0 e 2
void toon_light_factor(float occ, const float chroma[3], float contact, float bounce, float out[3]);

#endif
