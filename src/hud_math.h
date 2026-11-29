// Contas puras do HUD (sem Windows nem OpenGL), testadas em tests/test_hud_math.c
#ifndef HUD_MATH_H
#define HUD_MATH_H

enum { HUD_NONE = 0, HUD_SPRITE = 1, HUD_BAR_FILL = 2, HUD_3D = 3, HUD_GLYPH = 4 };   // GLYPH: letra do pacote novo

// tipo de uma textura do HUD pelo hash de desenho (tex_lhash)
int hud_kind(unsigned long long h);

#include <stddef.h>
#include <stdint.h>

// BMP 32 bits (BGRA, de baixo para cima). Pixels em RGBA como o OpenGL recebe (byte 0 = R), linha 0 = a de
// baixo da textura = primeira linha do arquivo. parse: out NULL só lê o tamanho; devolve 1 se válido.
int bmp32_parse(const unsigned char *buf, size_t n, int *w, int *h, uint32_t *out);
size_t bmp32_build(const uint32_t *rgba, int w, int h, unsigned char *out);   // bytes; out NULL = só o tamanho
unsigned long long rgba_hash(const uint32_t *p, size_t n);                    // FNV-1a 64 do RGBA exato

// fonte do pacote do HUD (bin\hd\hud\fonte\<hash>.bmp + .txt com o hash exato das cores): o que fazer no envio
enum { FONTE_KEEP = 0, FONTE_WRITE = 1, FONTE_REWRITE = 2 };    // REWRITE = cores mudaram (Brilho): gerar o pacote de novo
int hud_fonte_action(int bmp_exists, int txt_ok, unsigned long long txt_hash, unsigned long long cur_hash);

// sombra: alfa (w x h) desfocado (gaussiano separável, sigma por eixo, raio ceil(3*sigma)) numa saída com margem
// (w+2*padx) x (h+2*pady). Valor > 0 nunca arredonda para 0 (a borda da sombra não some).
void hud_shadow_mask(const unsigned char *alpha, int w, int h, int padx, int pady, float sx, float sy, unsigned char *out);

// HUD novo (A6). Preenchimento da barra cortado como no PlayStation: novo s do vértice em x de um preenchimento que vai
// de x0 (s0) a x1 (s1); full = largura da barra cheia nas mesmas unidades; right = ancorada à direita (Taz). Mantém o s
// da ponta ancorada e usa a inclinação da barra cheia. Sem corte (s linear de antes) se full <= 0, largura <= 0 ou
// largura > 1,02 * full.
float hud_fill_s(float x, float x0, float x1, float s0, float s1, float full, int right);
// medalhão: "cx cy d [e]" = centro em frações da imagem da silhueta de pé (cx da esquerda, cy de cima), diâmetro / altura
// e quanto o quad da silhueta é alargado na horizontal (1..2, padrão 1; frações valem para o quad já alargado)
int hud_medal_parse(const char *txt, float m[4]);
// alarga na horizontal cada grupo de k vértices (x) em volta do meio dele, por e; a sobra no fim fica como veio
void hud_widen(float *x, int n, int k, float e);
// silhueta na tela em X(s) = x0 + ax*s, Y(t) = y0 + ay*t (t = 0 embaixo da imagem). qx[0], qx[1] = x do medalhão em
// s = 0 e 1; qy[0], qy[1] = y em t = 0 e 1 (seguem o sentido dos eixos da silhueta)
void hud_medal_quad(float x0, float ax, float y0, float ay, const float m[4], float qx[2], float qy[2]);
// barra do poder (0.15.1). p_<silhueta>.txt: "dy" = linha do poder abaixo da linha da vida, em frações da altura da
// silhueta (0 < dy < 0,5); 1 se válido
int hud_power_parse(const char *txt, float *dy);
// barra do poder de uma peça do jogo: piece = 1º argumento da primitiva de sprite (nó + 8); node_bugs/node_taz = nós
// da barra do poder (tabela 0x4d6140, posições 4 e 5; 0 = ainda não criada). 1 = Pernalonga, 2 = Taz, 0 = outra peça
int hud_power_slot_of(unsigned piece, unsigned node_bugs, unsigned node_taz);
// largura da barra do poder para desenhar, em unidades da base (0..80), a partir da mostrada pelo jogo (w, inteira, anda
// 1 por tick) e do valor do poder (0..240 = 3 por unidade): parada ou descendo junto, segue o valor com a fração (sem o
// degrau de 3,75 px); enchendo ou esvaziando de uma vez (alvo a mais de 1 da mostrada), fica a do jogo
float hud_power_target(int w, int value);
// aproxima cur de target em dt segundos com constante de tempo tau (exponencial); tau <= 0: target
float hud_smooth(float cur, float target, float dt, float tau);
// x da ponta de fora do preenchimento com r unidades (o jogo desenha largura - 1), ancorado em anchor (right: Taz)
float hud_power_outer_x(float anchor, float sx, float r, int right);
// a moldura do poder aparece? w = largura mostrada da barra no jogo (-1 = não iniciada)
int hud_power_visible(int w);
// moldura nova (hd\hud\medalhao): usa o arquivo da pasta dos medalhões? Uma silhueta só com o medalhão carregado
// (a moldura foi desenhada para o quad alargado); sem ele fica a de hd\hud
int hud_frame_from_medal(int medal_file_ok, int is_silhouette, int medal_ok);
// menus da Opção 1: cor do vértice de uma letra (azul do menu -> azul-claro, amarelo -> amarelo-alaranjado; alfa igual)
void menu_color(float c[4]);
// debug: teclas que o Windows vê (Esc, Enter, setas) entram no estado do teclado do DirectInput (códigos DIK, 0x80)
void kbd_merge(unsigned char k[256], int (*down)(int vk));
// metade do tamanho (w/2 x h/2, mínimo 1): média 2x2 com a cor pesada pelo alfa (RGBA, byte 0 = R)
void rgba_half(const uint32_t *src, int w, int h, uint32_t *dst);

// menus da Opção 1 (M2): classe da letra pela cor original do vértice (antes de menu_color)
enum { MN_OTHER = 0, MN_WHITE, MN_BLUE, MN_YELLOW };
int menu_class(const float c[4]);
// retângulo de cada letra (célula inteira da textura 16x16, y0 < y1) e a classe dela
typedef struct { float x0, y0, x1, y1; int cls; } MN_BOX;
typedef struct { int ok; float x0, y0, x1, y1; } MN_RECT;
// junta as letras em linhas (mesma classe e mesma altura) e acha:
// - o item escolhido: linha amarela junto de uma azul (as duas se cruzando na horizontal), no máximo a um passo da
//   lista (a menor distância entre duas azuis) e a 2,5 alturas;
// - o título: uma linha branca sozinha (sem outra branca perto), em cima da lista (up = o y maior fica em cima na
//   tela), a mais de 1,15 passo e no máximo 3,2 alturas da linha de cima da lista.
void menu_find(const MN_BOX *g, int n, int up, MN_RECT *title, MN_RECT *cursor);
// fita atrás do título: q = x0, x1, ylo, yhi do quad (textura 512x128) e x onde a textura chega a s = 1/4 e 3/4 (as
// pontas não esticam). up = o y maior fica em cima na tela. A tinta das letras ocupa as linhas 7..15 de 16.
void menu_ribbon_quad(const MN_RECT *t, int up, float q[6]);
// a cenoura do item c (sem o vaivém) fica longe das letras das outras linhas? (a parte visível dela contra a faixa da
// tinta de cada letra; 0 também se c não vale)
int menu_carrot_clear(const MN_BOX *g, int n, const MN_RECT *c, int up);
// cenoura à esquerda do item: q = x0, x1, ylo, yhi (quadrado); phase 0..1 faz ela ir e voltar um pouco
void menu_carrot_quad(const MN_RECT *c, int up, float phase, float q[4]);
// fonte do Windows que o jogo usa nos menus (menu principal, Configuração) e que vira Lilita One: as de
// texto do jogo (Brady Bunch, Adelaide); a das teclas (Keystrokes) e as do sistema ficam
int menu_font_swap(const char *face);
// largura média (lfWidth) para a fonte nova ocupar o mesmo espaço que a do jogo num texto de amostra: orig_cx e new_cx =
// largura da amostra em cada fonte, new_ave = largura média natural da nova; 0 = não precisa estreitar
int menu_font_width(int orig_cx, int new_cx, int new_ave);
// peso (lfWeight) da Lilita One: estreitada mais de 3% para caber, os traços em pé (i, l, 1, I) afinam; o negrito do
// Windows (a Lilita não tem negrito: ele engrossa 1 px) devolve a espessura. 700 = negrito, 400 = normal
int menu_font_weight(int orig_cx, int new_cx);
// quanto (px, + para baixo) descer o texto da fonte nova para o topo das maiúsculas ficar onde o da fonte do jogo
// ficava; cap_* = distância do topo da célula ao topo do H, cell_* = altura da célula; mode = alinhamento do DrawText
enum { MN_DT_TOP, MN_DT_VCENTER, MN_DT_BOTTOM };
int menu_font_dy(int mode, float cap_o, float cell_o, float cap_n, float cell_n);
// linha de uma lista (o jogo apaga a linha de baixo depois, por cima do que passou da de cima): a tinta da fonte nova,
// do topo das maiúsculas (cap, da célula) até o pé do g (inkb), dentro da altura h da linha. Sem caber: encolhe
// (scale < 1) e encosta no topo; cabendo: centra. dy = quanto descer a célula (px, negativo sobe)
void menu_fit_row(float h, float cap, float inkb, float *dy, float *scale);
#endif
