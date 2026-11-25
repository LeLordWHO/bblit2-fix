# Projeto A, etapa A6: HUD novo (medalhões e barra em 6 partes)

Etapa no quadro "Próximos passos do BBLIT2 Fix": A6, antes dos testes do Night (A7) e da v0.15.

## Intenção

As silhuetas pretas e as barras do HUD ficam com cara de rascunho ao lado do jogo remasterizado. O Night quer o HUD da imagem `HUD1_exemplo.png`:
- um medalhão com o retrato colorido de cada personagem, tirado da arte do próprio jogo;
- uma barra em cápsula dividida em 6 partes.

A disposição e o comportamento continuam os do jogo.

- **Metas:** o mesmo HUD do jogo, com outra aparência. Mesma posição, mesmo deslize de entrada e saída, mesma pausa, mesmo piscar ao levar dano, mesmo espelho do personagem ativo.
- **Fora da meta:** HUD com regras próprias (lógica, estados novos); trocar contadores, números e ícones 3D (cenoura, moeda, claquete).
- **Anti-metas:**
  - HUD maior que o original, tapando a fase;
  - arte nova dos personagens criada do zero;
  - qualquer imagem do jogo no repositório.

## O que o jogo faz hoje (pesquisa da A6, `0x461990`–`0x463E80`)

- **Desenho de cada personagem:** dois quads por personagem. Um é a silhueta com a moldura da barra: Pernalonga `6153c0570df99ae9`, 256x64; Taz `3ff28889dc2f9625`, 128x64. O outro é o preenchimento, uma faixa de 128x8 (`16463c6abc682e5c` / `6da516a4789678d7`).
- **Vida:** de 0 a 6, desenhada em até 80 px da base 512x240. A largura mostrada anda 1 px por tick.
- **Dano:** o preenchimento pisca, 4 ticks sim e 4 não, por uns 60 ticks.
- **Personagem ativo:** só o espelho indica. Ele fica riscado quando a troca não é possível.
- **Recorte do preenchimento:** no PlayStation o preenchimento era cortado na largura mostrada. No PC, a textura inteira é espremida nessa largura.

## Abordagens

1. **Trocar as quatro texturas pelo pacote HD do HUD, cortar o preenchimento e desenhar o medalhão preso à silhueta (escolhida).**
   - O `tools/hd_menu/hud.py` já amplia as texturas do HUD exportadas pelo mod, no PC do jogador. Ele passa a gerar também:
     - medalhão + moldura no lugar das duas silhuetas;
     - a barra em 6 partes no lugar dos dois preenchimentos.
   - O mod corta o preenchimento na largura mostrada, como o PlayStation fazia; a barra do Taz é ancorada à direita.
   - **O medalhão é uma peça a mais, desenhada pelo mod logo depois da silhueta, presa a ela** (revisto depois de medir: na textura do Taz sobram só ~124 px de 1440 à direita da barra, pouco para um medalhão do tamanho do do Pernalonga). Ele usa a posição e a cor do quad da silhueta, então acompanha deslize, pausa e escurecimento, e pode passar um pouco da borda da textura original. A silhueta vira só a moldura da barra.
   - Tudo o que o jogo controla (posição, deslize, pausa, piscar, espelho, tela dividida) continua funcionando sozinho.
2. **O mod desenha um HUD próprio a partir da memória do jogo.** Seria preciso recriar o deslize, a pausa e o piscar, e cada estado esquecido vira defeito. Descartada.
3. **Medalhão por shader.** Mais código no OpenGL, sem ganho sobre imagens geradas uma vez. Descartada.

## Como fica

- **Medalhão:**
  - borda em selo (ondulada), creme com contorno escuro;
  - fundo azul com retícula de pontos;
  - o retrato no centro: do Pernalonga, do ícone "1 jogador" (`Play1.bmp`); do Taz, do rosto na tela de título (`brazilian.bmp`).
  - Os dois saem do jogo do jogador, ampliados pelo mesmo Real-ESRGAN do pacote, e o fundo azul de anéis é separado do personagem.
  - Pernalonga à esquerda da barra; Taz à direita, espelhado.
- **Moldura da barra:**
  - cápsula azul-marinho com contorno claro e contorno externo escuro;
  - ponta chanfrada do lado de fora;
  - 6 divisões iguais (uma por ponto de vida).
- **Preenchimento:** amarelo para laranja com brilho em cima, com as mesmas 6 divisões. O corte vai revelando as partes, inclusive a parte do meio enquanto a largura anda.
- **Tamanho:** a barra fica exatamente onde está hoje. O medalhão tem diâmetro de 3/4 da altura da silhueta (cerca de 205 px em 1440), centrado na linha da barra e encostado na ponta de dentro dela: à esquerda no Pernalonga e à direita no Taz. Fica na mesma faixa do HUD de hoje; do lado do Taz, passa uns 90 px da borda original.
- **Medidas** (captura de 2560x1440, vida cheia): o preenchimento do Pernalonga cai na textura dele em x 105–250 e y 31–38 (de 256x64); o do Taz, em x 3,3–90,7 e y 33,7–40,3 (de 128x64). Os dois preenchimentos têm ~300 px = 80 × 3,75.
- **Sem mudança:** o espelho, os contadores, os números e os ícones 3D ficam como o jogo desenha.

## Configuração

- **`[hud] style`:**
  - `1` = medalhões (padrão quando o pacote os tiver);
  - `0` = o HUD HD de antes.
  - O pacote grava a moldura, a barra e os dois medalhões numa pasta própria (`hd\hud\medalhao`), e o mod escolhe a pasta pelo `style`. Sem essa pasta, o HUD fica o de antes (só com o corte).
- **Corte do preenchimento:** vale sempre; é a correção do comportamento original.

## Verificação

- **Testes em Python (`tools/hd_menu/test_hud.py`):**
  - forma do selo;
  - posições das 6 divisões (cada uma = 80/6 px da base, na escala 4x);
  - transparência fora das formas;
  - tamanho de saída 4x;
  - espelhamento do Taz;
  - retrato dentro do círculo.
- **Testes em C:** a conta do corte (u para uma largura e uma âncora) e a posição do medalhão a partir do quad da silhueta, como funções puras.
- **No jogo** (Claude ou Night):
  - vida cheia e dano (piscar e descida suave);
  - troca de personagem (espelho);
  - pausa;
  - entrada e saída do HUD;
  - `style=0`.

## Riscos e perguntas em aberto

- **2ª barra (slots 4/5, máximo 240):** usa o mesmo preenchimento da vida. O Night não a quer no HUD novo (na imagem dele ela foi um engano). Se o jogo a desenhar, sai também em 6 partes, abaixo da principal; fica anotado.
- **Recorte do Taz na tela de título:** o braço e o corpo do Pernalonga passam por trás. A posição exata fica para o construtor, conferida em imagem.
- **Quem é quem nos dois preenchimentos de 128x8:** não importa, porque os dois recebem a mesma barra.

## Revisão 2 (25/11, depois do teste no jogo): visual da "Opção 1"

O Night mandou a imagem "Opção 1: remaster 2D vibrante" e pediu o HUD igual a ela, mantendo as 6 partes da barra:

- **Medalhão:** sem a borda ondulada creme. Anel dourado grosso com brilho (claro em cima à esquerda, escuro embaixo à direita), contorno escuro fino por fora e por dentro, fundo azul em degradê redondo (claro no meio), retrato do mesmo jeito.
- **Barra:** cápsula com a ponta de fora redonda, borda dourada com brilho e contorno escuro; vazio escuro com 5 divisórias discretas. Preenchimento em degradê ao longo da barra, vermelho na ponta do medalhão até amarelo na outra, com brilho em cima e as 5 divisórias. No Taz o degradê é espelhado (vermelho do lado do medalhão), então com pouca vida as duas barras ficam vermelhas.
- **Relógio no lugar do espelho:** as duas texturas do espelho (normal e riscado) viram um relógio de bolso dourado (mostrador claro, ponteiros, argola em cima); o riscado ganha um X vermelho como o original. Continua mostrando quem está ativo e quando a troca está bloqueada.
- Tamanhos e lugares não mudam.

Menus e ícones da mesma imagem (fonte nova em todos os menus, faixa no título da pausa, cenoura como cursor, ícones A/B) são outra etapa, com design próprio.
