# Tela "Carregar Jogo" em 16:9 (no estilo do menu principal novo)

Pedido do Night (26/11, 06:08), com uma imagem de referência 1344x756 (a maior que ele consegue gerar): refazer a tela
de carregar jogo no mesmo estilo do menu principal 16:9: anéis azuis com luz, título em creme no topo, painel de vidro
escuro com cantos arredondados no meio com a lista de jogos salvos, a linha escolhida em dourado com uma cenoura à
direita, setas creme para rolar a lista, e os três botões embaixo (mão "Voltar", lixeira "Suprimir", engrenagem
"Carregar") com rótulos grandes. A imagem dele não vai para o repositório.

## Intenção

Depois do menu principal novo, a tela de carregar é a próxima que o jogador vê e hoje destoa: anéis escuros do jogo,
painel retangular, letras azuis pequenas e ícones antigos. O Night quer as duas telas com a mesma cara.

## Objetivos

- A tela inteira em 16:9 na resolução do monitor, sem nada esticado nem borrado nas letras.
- A lista mostra os jogos salvos de verdade (nome da fase, data, hora, porcentagem), com rolagem e escolha como no jogo.
- Mouse, teclado e controle funcionam como hoje (o jogo continua decidindo tudo; o mod só desenha e traduz o ponto).

## Fora do escopo

- Mudar o que a tela faz (carregar, apagar, voltar) ou o formato dos jogos salvos.
- As outras telas 2D (configuração, aberturas): continuam como estão.
- Animações: o jogo só redesenha a tela quando algo muda.

## Abordagens

| | Escolhida | Descartadas |
|---|---|---|
| Fundo | Anéis da própria imagem do Night (1344x756), sem o painel, o título e os botões, ampliados 2x com o modelo anime já usado nas texturas HD | Gerar os anéis do zero: ficaria diferente da imagem que ele aprovou. Usar o fundo do menu principal: os personagens e o logo ocupam o meio |
| Painel, título, linhas, setas | Desenhados pelo mod na resolução do monitor: painel de vidro (cantos arredondados, borda clara fina), textos em Lilita One, faixa dourada e cenoura na linha escolhida, setas creme | Tirar da imagem: a lista muda a cada jogo salvo e as letras ampliadas ficariam moles |
| Botões | Ícones (mão, lixeira, engrenagem) e a cenoura recortados da imagem e ampliados (como os ícones do menu principal); rótulos desenhados pelo script em alta resolução, normal e realçado | Ícones do jogo: o Night quer os da imagem |
| Itens | Como no menu principal: o mod desenha a tela toda e traduz mouse e controle para os itens do jogo (lista, setas, botões) | Mover os itens do jogo na memória |

## Como funciona

**Script (`tools/hd_menu/carregar16x9.py`)**, a partir da imagem do Night:

1. Acha o centro dos anéis, tira o painel, o título, os botões, as setas e a cenoura e completa os anéis por baixo
   (o mesmo polar + diferença local do `menu16x9.py`), e amplia o fundo 2x.
2. Recorta os ícones e a cenoura pelo contorno e os amplia; desenha os rótulos (Voltar, Suprimir, Carregar) normal e
   realçado e o título.
3. Grava em `bin\hd\carregar16x9\` com um `layout.ini`: posições do painel, das linhas, das setas e dos botões, em
   pixels do fundo.

**Mod**, com a pasta presente e a tela de carregar na tela (menu 7: a lista tipo 7 "SAVEGAMELISTBOX", as duas setas e os
botões Carregar e Voltar visíveis):

- Fundo, painel, título, setas e botões saem do pacote; o item sob o cursor ou o controle fica realçado.
- As linhas vêm do próprio jogo: o texto que ele escreve em cada linha da lista (DrawTextA dentro da lista, uma por
  linha de 22 pixels, a partir da linha do topo em +0xec e do total em 0x4d226c). O jogo escreve a linha escolhida em
  branco e as outras em azul (visto na tela em 26/11); é por essa cor que o mod sabe qual é a escolhida. O mod escreve
  cada uma em Lilita One no painel novo: branca, a porcentagem em azul claro; a escolhida em dourado sobre a faixa, com
  a cenoura.
- Mouse: um ponto numa linha do painel vira o centro da linha correspondente do jogo; nas setas e nos botões, o centro
  do item do jogo; fora deles, um ponto vazio. O controle e as setas do teclado seguem as posições novas (como
  `m16_fe_fix`).
- Sem a pasta, ou se a tela não for reconhecida, fica o desenho de hoje.

## Decisões do Claude (o Night pode trocar)

- "Suprimir" fica sempre na tela, como na imagem; sem jogo escolhido, em tom apagado (o jogo o escreve em azul escuro).
- Lista vazia: o painel fica vazio, sem texto extra.
- Mais jogos salvos que linhas: as setas aparecem como o jogo as mostra; sem rolagem, ficam apagadas.

## O que falta descobrir no jogo (antes do código)

- Onde o jogo guarda o estado de "Suprimir" (ativo ou apagado): +0xac do item ou a cor com que ele escreve o rótulo.
