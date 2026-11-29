// Nomes fixos de objetos do OpenGL que o mod cria (altos, para não cruzar com os do jogo). Cada faixa tem base e
// quantidade; as faixas não podem se sobrepor (tests/test_toon.c confere).
#ifndef GLNAMES_H
#define GLNAMES_H
#define GLN_FX_BASE     0x7B1B0100u   // pós-processamento: interna, tela, bloom A, bloom B (FX_N)
#define GLN_FX_N        4u
#define GLN_TOON_BASE   0x7B1B0110u   // contorno: máscara, profundidade do pré-passe, profundidade da cena; sombras de
#define GLN_TOON_N      6u            // contato: 2; luz rebatida: cor da cena em meia resolução
#define GLN_MEDAL_BASE  0x7B1B0120u   // HUD novo: um medalhão por personagem
#define GLN_MEDAL_N     2u
#define GLN_MENU_BASE   0x7B1B0128u   // menus da Opção 1: fita do título e cenoura do cursor
#define GLN_MENU_N      2u
#define GLN_VA_BASE     0x7B1B0130u   // 0.15: cópia da cena para o ajuste do menu Vídeo no fim da cena
#define GLN_VA_N        1u
#define GLN_POWER_BASE  0x7B1B0134u   // 0.15.1: barra do poder, 2 molduras (uma por personagem) + 2 preenchimentos azuis
#define GLN_POWER_N     4u
#define GLN_SHADOW_BASE 0x7B1B0200u   // sombras do HUD (sh_make), uma por textura do HUD
#define GLN_SHADOW_N    0x1000u
#endif
