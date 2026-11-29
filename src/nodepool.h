#ifndef NODEPOOL_H
#define NODEPOOL_H
#include <stdint.h>
// Pool de nós de 0x78 bytes do jogo (base em 0x4d28c4, quantidade word em 0x4d28c8). Cada fase o dimensiona
// (cabeçalho + 5) para o alcance original dos objetos; quando falta nó, o jogo trava num "jmp $".
#define NODEPOOL_STRIDE 0x78
#define NODEPOOL_MAX 32767          // a quantidade é lida com movsx de uma word
// quantas entradas o pool do mod terá para uma fase que pediu count (<= 0: não troca, devolve count)
int nodepool_target(int count);
// prepara count entradas como o jogo faz em 0x460880: entrada zerada e dword +4 = 1 (livre)
void nodepool_init(uint8_t *base, int count, int stride);
// codifica "movsx edx, word ptr [addr]" (7 bytes), a 1ª instrução do alocador 0x460970
void nodepool_movsx_edx(uint8_t out[7], uint32_t addr);
#endif
