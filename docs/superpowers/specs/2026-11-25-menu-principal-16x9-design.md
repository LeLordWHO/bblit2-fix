# Menu principal em 16:9 (remaster ilustrado)

Pedido do Night (25/11, 20:47), com uma imagem de referência 16:9 (2730x1536): recriar a tela do menu principal
seguindo a direção de arte, a proporção e o layout da imagem: anéis azuis com luz radial, logo em cima, Pernalonga e Taz
no meio, as cinco opções em arco com ícones HD e rótulos em maiúsculas laranja/amarelo com contorno escuro, sem cortar
acentos nem cedilhas, e com os estados de seleção de cada item.

## Intenção

A tela inicial é a primeira coisa que o jogador vê. Hoje ela é a arte 4:3 do jogo ampliada, com as laterais completadas;
o Night quer a versão ilustrada da imagem dele ocupando a tela inteira, com os itens espalhados pelo 16:9.

## Abordagens

| | Escolhida | Descartadas |
|---|---|---|
| Arte | A própria imagem do Night é a base: o logo, os personagens e os ícones vêm dela. O script só tira os rótulos escritos (e o brilho do item marcado) e completa os anéis por baixo | Redesenhar logo e personagens: o Claude não desenha personagens nem logotipos conhecidos; a imagem do Night já é o desenho que ele quer |
| Itens | O mod desenha a tela inteira (imagem + rótulos + destaque) e só traduz o mouse e o controle: a área de cada item na imagem vira o centro do item do jogo | Mover os itens do jogo (memória): o jogo trabalha em 640x480 e os itens da imagem saem dessa área no 16:9 |
| Rótulos | Desenhados pelo script em alta resolução (Lilita One, maiúsculas, degradê amarelo-laranja, contorno marrom-escuro, sombra), um normal e um realçado por item | GDI em tempo real: sem suavização no contorno e no degradê |
| Destaque | Item sob o cursor/controle: rótulo realçado, brilho dourado atrás do ícone e o ícone 6% maior | Animação contínua: o jogo só redesenha o menu quando algo muda |

## Como funciona

**Script (`tools/hd_menu/menu16x9.py`)**, a partir do caminho da imagem do Night (nada dela vai para o repositório):

1. Acha o centro dos anéis (menor variação do brilho por raio nas bordas).
2. Marca os rótulos (o que não é azul dentro da caixa de cada um) e o brilho em volta do capacete (o que fica fora do
   contorno escuro do ícone), e completa esses lugares com os anéis: transformação polar, interpolação ao longo do
   ângulo no mesmo raio só a partir de anel limpo, volta para a imagem com borda suave.
3. Recorta cada ícone pelo contorno escuro (preenchimento a partir da borda da caixa) com alfa suave.
4. Desenha os rótulos (normal e realçado) e o brilho de cada ícone.
5. Grava em `bin\hd\menu16x9\`: `fundo.bmp`, `icone_N.bmp`, `brilho_N.bmp`, `rotulo_N.bmp`, `rotulo_N_hl.bmp` (32 bits,
   alfa pré-multiplicado) e `layout.ini` (posições em pixels da imagem e o nome do item do jogo).

**Mod**, com a pasta presente e o menu principal na tela (os cinco itens de imagem com os nomes do jogo):

- A imagem da janela sai inteira do pacote: fundo ampliado para a janela (uma vez por tamanho), rótulos e, no item
  realçado, brilho + ícone maior. O desenho do jogo (4:3) não aparece nessa tela.
- Mouse: ponto da janela dentro da área de um item (ícone + rótulo) vira o centro do retângulo desse item no jogo; fora
  das áreas, um ponto vazio. O realce segue o item que o jogo marcou (descritor +0x10).
- Controle: as setas andam pelas posições da imagem e o cursor vai para o centro visual do item.
- Sem a pasta, ou em qualquer outra tela, nada muda.

## Anti-objetivos

- Mudança na lógica do menu (os cliques continuam indo para os itens do jogo).
- Letra cortada, acento ou cedilha sumidos; rótulo encostando no ícone ou em outro rótulo.
- Arte do Night no repositório.

## Deixado para o construtor

- Margem das máscaras, tamanho do brilho e cores exatas do degradê, a partir das fotos.
- Escala dos rótulos: altura das maiúsculas medida nos rótulos da imagem.
