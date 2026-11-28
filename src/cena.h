// B6: carregador das texturas do cenário (hd\cena\<assinatura>.bmp, 4x). Só a parte pura: o nome do arquivo como
// assinatura, o índice das assinaturas que têm BMP, a conferência de 4x e a tabela por nome de textura do GL com a
// cópia 1x da original (para o Ctrl+F12 voltar às originais).
#ifndef CENA_H
#define CENA_H
#include <stdint.h>

// 1 se name é exatamente 16 dígitos hex (qualquer caixa) + ".bmp" (qualquer caixa) e a assinatura não é 0
int cena_sig_from_name(const char *name, unsigned long long *sig);

typedef struct { unsigned long long *v; int n, cap; } CENA_IDX;
int cena_idx_add(CENA_IDX *x, unsigned long long sig);              // 0 se faltou memória
void cena_idx_sort(CENA_IDX *x);                                    // ordena e tira repetidas
int cena_idx_has(const CENA_IDX *x, unsigned long long sig);        // busca binária (depois do sort)
void cena_idx_free(CENA_IDX *x);

// o BMP serve: exatamente 4x a largura e 4x a altura da original
int cena_size_ok(int w, int h, int W, int H);

// textura do GL trocada (ou que trocaria com as novas ligadas): nome, assinatura, tamanho 1x, formato e a original
typedef struct { unsigned name; unsigned long long sig; int w, h, ifmt; uint32_t *orig; } CENA_TEX;
typedef struct { CENA_TEX *e; int n, cap; } CENA_TAB;
// copia orig (w*h pixels); nome repetido troca a entrada; NULL se faltou memória (a tabela fica sem aquele nome)
CENA_TEX *cena_tab_put(CENA_TAB *t, unsigned name, unsigned long long sig, int w, int h, int ifmt, const uint32_t *orig);
CENA_TEX *cena_tab_get(CENA_TAB *t, unsigned name);
int cena_tab_drop(CENA_TAB *t, unsigned name);                      // 1 se tirou
// pedaço (linhas contíguas de w pixels) copiado para a original; 0 e nada muda se sai da textura
int cena_tab_patch(CENA_TEX *e, int x, int y, int w, int h, const uint32_t *px);
void cena_tab_free(CENA_TAB *t);

// cores exatas da original que cada BMP refaz (hd\cena\cores.txt, linhas "<assinatura> <rgba_hash>" em hex; a mesma
// assinatura pode ter mais de uma linha). A assinatura é do desenho e não vê as cores: uma variante de cor da mesma
// textura em outra fase não pode receber o BMP.
typedef struct { unsigned long long sig, cor; } CENA_COR;
typedef struct { CENA_COR *v; int n, cap; } CENA_CORES;
int cena_cores_parse(CENA_CORES *c, const char *text);             // quantas linhas válidas; ordena
// 1 se a assinatura não tem linha (como antes) ou se uma das linhas dela tem essas cores
int cena_cores_ok(const CENA_CORES *c, unsigned long long sig, unsigned long long cor);
void cena_cores_free(CENA_CORES *c);
#endif
