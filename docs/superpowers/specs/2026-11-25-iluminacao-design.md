# Etapa 2 (0.15): iluminação da cena

Pedido do Night (25/11, 20:01): depois de validar as letras e caixas de texto dos menus, "aplique melhorias na iluminação".
O Night estava fora do computador; a técnica e os padrões são escolha do Claude, todos reguláveis no `bblit2fix.ini`.
Da 0.15 em diante o mod pode exigir mais da máquina (referência: RTX 3080 do Night).

## Intenção

Dar à cena a sensação de luz "de verdade", na linha dos ports com ray tracing que o Night citou, sem trocar a arte do jogo.
O cenário do PlayStation tem a luz pintada nas cores dos vértices e quase não muda de tom entre uma parede e o chão.
Os personagens já ganharam volume na etapa A4. Agora o cenário também ganha forma, e a cor de uma superfície passa a
tingir de leve o que está perto dela, como a luz rebatida.

## Objetivos

- **Luz do sol no cenário**: faces viradas para a luz um pouco mais claras, faces de costas um pouco mais escuras.
  A luz é a mesma do volume dos personagens (fixa em relação à câmera, de cima e da esquerda), então tudo combina.
- **Luz rebatida**: perto de uma superfície colorida, as outras recebem um pouco da cor dela (grama verde nas pernas
  do Pernalonga, parede de madeira quente no chão ao lado).
- Cada efeito com força própria no ini; 0 desliga.
- Funciona com qualquer `fps` e com a tela dividida, sem tremer.

## Fora do escopo

- Ray tracing de verdade (o jogo projeta a geometria na CPU e manda só triângulos 2D; fica para um projeto à parte).
- Luz presa ao mundo (sol que não gira com a câmera): o mod não tem a matriz da câmera em coordenadas do mundo.
- Sombras projetadas de verdade e reflexos.

## Anti-objetivos

- Cores erradas, estouro de branco ou cena escura demais no geral.
- Efeito por cima do HUD, dos menus, de textos ou sprites (z = 0).
- Facetas duras nos polígonos grandes do chão.
- Mudança na jogabilidade.
- Queda de quadros perceptível a 144 Hz com MSAA 4× e supersampling 2×.

## Abordagens consideradas

| Efeito | Escolhida | Descartadas |
|---|---|---|
| Luz do sol | Por pixel, com a normal tirada da profundidade do pré-passe (o mesmo cálculo das sombras de contato), suavizada pelo desfoque que respeita a profundidade | Por vértice, como o volume: o cenário vem em blocos grandes e as normais dos pontos não são confiáveis; mais trabalho e risco no caminho da repetição |
| Luz rebatida | Em tela, meia resolução: as mesmas amostras das sombras de contato leem a cor da cena do próprio quadro, copiada antes do HUD (ver "Decidido na construção") | Cópia nova da cor do quadro atual: exige resolver o MSAA duas vezes por quadro; o atraso de um quadro (7 ms a 144 Hz) não aparece numa luz suave |
| Composição | Um passe só, "modulação 2×": fator de 0 a 2 sobre a cor do jogo (abaixo de 1 escurece, acima clareia), com o mesmo teste de profundidade das sombras de contato | Passes separados: mais leituras de tela e risco de ordem entre eles |

## Como funciona

1. O passe das sombras de contato (meia resolução) passa a escrever, além da oclusão, a normal do pixel e a luz
   rebatida (cor). As texturas de meia resolução ganham cor (RGBA).
2. A luz do sol é `meio = 0.5 + 0.5 · (n · L)`, levada ao fator `1 + sun · 0,7 · (meio − 0,75)`: a face média (virada para a
   câmera) não muda, então o brilho geral da cena fica igual (medido: média da imagem 72,7/97,0/57,4 com, 72,5/96,6/57,9 sem).
3. A luz rebatida soma, para cada amostra que a superfície "enxerga" (mesma regra da oclusão), a cor da cena (deste quadro, antes do HUD)
   naquele ponto, pesada pelo cosseno e pela distância; o resultado multiplica a cor do jogo:
   `cor × (1 + bounce · rebatida)`. Amostras onde há HUD, menus ou sprites na frente (profundidade da lista principal)
   não contam.
4. Desfoque que respeita a profundidade (o que já existe), agora nos três canais.
5. Composição única: `cor_final = cor_do_jogo × sol × (1 − contato · oclusão) × (1 + rebatida)`, com teto para não estourar.

Com `sun_light=0` e `bounce_light=0`, o resultado é o mesmo das sombras de contato de hoje.

## Configuração (`[toon]`)

| Chave | Padrão | Faixa |
|---|---|---|
| `sun_light` | 50 | 0 a 100 |
| `bounce_light` | 40 | 0 a 100 |

Shift+F11 (com `debug=1`) ganha duas vistas: só a luz do sol e só a luz rebatida. Ctrl+F11 alterna entre os valores do
ini, desligado e o dobro, para comparar.

## Decidido na construção

- A rebatida lê uma cópia própria da cor da cena do quadro atual, feita no mesmo momento da cópia da profundidade
  (antes do HUD: FBO resolvido -> FX_FULL -> meia resolução). A primeira versão lia o quadro anterior; a revisão da
  etapa 2 trocou para o atual, sem atraso nem HUD na cor. Lendo a textura do pós-processamento direto, as vistas de diagnóstico se realimentavam e apagavam a cor.
- Quantidade da rebatida: `min(1, peso)` (um peso inteiro nas 12 amostras já dá a cor toda); com `3·peso/12` a cor
  ficava abaixo de um nível de 8 bits.
- Padrões 50/40: com 35/30 a diferença quase não aparecia nas fotos; o dobro (70/60) ainda fica natural.
- Custo medido: 143 fps a 2560x1440 com interno x2 e MSAA 4x.

## Etapas

1. **L1 luz do sol**: normal no passe das sombras, fator do sol, composição 2×, opção, vista de diagnóstico, testes da conta.
2. **L2 luz rebatida**: leitura da cor da cena do quadro (antes do HUD), soma ponderada, opção, vista, testes da conta.
3. **L3 teste no jogo**: fases variadas, HUD, pausa, tela dividida, Brilho do menu Vídeo, medição de tempo no log, fotos
   ligado × desligado; revisão independente (Fable).

## Como verificar

- Fotos F12 nas mesmas cenas com cada efeito ligado e desligado (Shift+F11 e `sun_light=0`/`bounce_light=0`).
- Nada por cima do HUD nem da pausa.
- O log mostra o tempo do passe; nenhum ajuste do `auto_quality` a mais do que antes.

## Deixado para o construtor

- Constantes de ganho (`k1`, `k2`, peso da rebatida) a partir das fotos.
- Se a rebatida precisa de mais amostras que as 12 das sombras de contato.
