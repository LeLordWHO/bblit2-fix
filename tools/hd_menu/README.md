# Pacote HD dos menus (opcional)

Gera a pasta `bin\hd` que o `dinput.dll` do BBLIT2 Fix usa nos menus 2D:

- **ícones, logos e fundos ampliados 4×** com o [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (modelo `RealESRGAN_x4plus_anime_6B`, licença BSD-3), rodando pelo `onnxruntime`, sem PyTorch;
- **tela inicial em azul escuro**: os anéis azul-claro da tela inicial (e o pedaço de fundo que vem desenhado nos ícones dela) ganham as cores dos anéis da tela de configuração. As sombras e os brilhos continuam por cima. Para manter o azul original, use `--sem-tela-escura`.

![tela inicial com o pacote HD](../../docs/menu_hd.jpg)

O mod mistura cada ícone HD com o fundo já pronto, então não aparece o retângulo do ícone. As laterais 16:9 são desenhadas com os anéis medidos na própria imagem HD.

## Como gerar

```
pip install numpy scipy pillow opencv-python scikit-image onnx onnxruntime
python make_pack.py "C:\Jogos\BBLIT2\data" "C:\Jogos\BBLIT2\bin"
```

Na primeira vez o script baixa o modelo (18 MB) do GitHub do Real-ESRGAN e converte para ONNX na pasta `cache`. Leva uns 5 minutos na CPU e ocupa cerca de 100 MB.

Se o Python tiver o PyTorch com CUDA (placa NVIDIA), a ampliação roda na placa de vídeo (`esrgan_torch.py`, o mesmo modelo, com o mesmo resultado) e fica bem mais rápida; sem ele, roda no processador pelo onnxruntime, como sempre. O script diz qual dos dois está usando.

Arquivos gerados:

| Arquivo | O que é |
|---|---|
| `bin\hd\<nome>.bmp` | a imagem 4× |
| `bin\hd\1x\<nome>.bmp` | versão 1× que substitui a original (só a tela inicial e os ícones dela, quando recoloridos) |

Para desligar sem apagar a pasta: `menu_hd=0` em `[video]` no `bblit2fix.ini`.

## HUD em HD (0.13)

O HUD da fase (silhuetas do Pernalonga e do Taz, barras de vida, ícones) vem das texturas do próprio jogo, que só existem enquanto ele roda. Por isso são duas etapas:

1. Com `hud_hd=1` em `[video]`, jogue uma fase até o HUD aparecer. O mod salva cada textura do HUD em `bin\hd\hud\fonte\<hash>.bmp`.
2. Rode o `make_pack.py` de novo. Ele amplia cada uma 4× e grava em `bin\hd\hud\<hash>.bmp`:
   - silhuetas em preto e branco são **retraçadas** (o contorno vira curva suave, sem serrilhado e sem o borrão do ESRGAN);
   - ícones coloridos vão pelo Real-ESRGAN, com o alfa ampliado à parte;
   - os degradês das barras são só ampliados.

Se você mudar o "Brilho" do menu Vídeo, as cores das texturas mudam: o mod exporta a fonte de novo (e avisa no log) e basta rodar o `make_pack.py` outra vez.

A folha `bin\hd\hud\hud_comparacao.png` mostra cada textura original (ampliada sem suavizar) ao lado da HD. Sem a pasta `hud`, o HUD continua como antes (xBR).

| Arquivo | O que é |
|---|---|
| `bin\hd\hud\fonte\<hash>.bmp` | textura original do HUD, exportada pelo mod |
| `bin\hd\hud\<hash>.bmp` | a mesma, 4×, que o mod usa no lugar |
| `bin\hd\hud\hud_comparacao.png` | original × HD lado a lado, para conferir |

**As imagens geradas são do jogo: use no seu computador e não distribua o pacote.** Este repositório tem só os scripts.

## HUD com medalhões (0.15)

O mesmo `make_pack.py` grava também `bin\hd\hud\medalhao`: a barra de vida em cápsula com 6 partes e um medalhão com o
retrato de cada personagem. Os retratos saem das imagens do próprio jogo (o Pernalonga do ícone "1 jogador",
`Play1.bmp`, e o Taz da tela de título, `brazilian.bmp`), com o fundo azul tirado e ampliados pelo Real-ESRGAN.

| Arquivo | O que é |
|---|---|
| `medalhao\<hash da silhueta>.bmp` | a moldura da barra, no lugar da silhueta |
| `medalhao\<hash do preenchimento>.bmp` | o preenchimento em degradê (vermelho do lado do medalhão até amarelo), com as divisórias |
| `medalhao\<hash do espelho>.bmp` | o relógio de bolso no lugar do espelho (normal e riscado) |
| `medalhao\m_<hash>.bmp` e `.txt` | o medalhão e onde o mod o desenha, preso à silhueta |
| `medalhao\p_<hash da silhueta>.bmp` e `.txt` | 0.15.1: a moldura da barra do poder (do tamanho da moldura da silhueta) e a distância da linha do poder |
| `medalhao\q_<hash do preenchimento>.bmp` | 0.15.1: o preenchimento azul da barra do poder (faixa mais fina, sem divisórias) |
| `medalhao\medalhao_previa.png` | prévia das duas pontas do HUD, para conferir |

Sem a pasta `medalhao`, o HUD fica nas silhuetas de `bin\hd\hud`. O preenchimento da barra é sempre cortado pela vida,
como no PlayStation (no PC ele vinha espremido).

## Letras novas dos menus (0.15)

O mod troca as letras dos menus do jogo (pausa, inventário, dicas) por letras na fonte
[Lilita One](https://fonts.google.com/specimen/Lilita+One) (licença OFL), com contorno escuro, e muda as cores: o item
escolhido fica amarelo-alaranjado e os outros azul-claro. Os números do HUD também mudam.

1. Jogue até um menu aparecer: o mod salva as letras originais em `bin\hd\letras\fonte`.
2. Rode o `make_pack.py`: ele baixa a fonte para `cache` (com o `OFL.txt`) e grava `bin\hd\letras\<hash>.bmp`.

Letra sem imagem no pacote fica como antes (xBR).

## Fita, cenoura, botões e ícones 3D (0.15)

- **Fita do título:** o título branco de uma lista (como "PAUSA JOGADOR 1") ganha uma fita creme atrás.
- **Cenoura:** o item escolhido (a linha amarela) ganha uma cenoura à esquerda, que vai e volta um pouco.
- **Botões do controle** (`[pad] button_prompts=2`): A, B, X e Y ficam redondos, cheios na cor do botão, com brilho e letra
  branca.
- **Ícones 3D do HUD:** a claquete, as folhas da cenoura e a moeda ganham textura nova, no mesmo lugar da original.
- **Menu principal e Configuração:** o texto que o jogo desenha pelo Windows (fonte Brady Bunch) passa para a Lilita
  One, estreitada para caber no mesmo espaço. O `make_pack.py` copia a fonte (e a licença) para `bin\hd\letras`. A
  fonte das teclas fica.

O `make_pack.py` grava a fita e a cenoura em `bin\hd\menu` e os ícones 3D em `bin\hd\hud\medalhao`. As folhas e a moeda
partem das texturas que o mod salva em `bin\hd\hud\fonte`: jogue uma fase antes de gerar o pacote. Sem esses arquivos,
fica o de antes.

## Menu principal em 16:9 a partir de uma imagem (0.15)

`menu16x9.py` monta a tela inicial em 16:9 a partir de uma imagem ilustrada com o mesmo layout da tela do jogo: anéis
azuis ao fundo, logo em cima, os personagens no meio e as cinco opções em arco, cada uma com ícone e rótulo escrito.
A imagem é do usuário e não vai para o repositório.

```
python tools/hd_menu/menu16x9.py minha_tela.png C:\BBLIT2\bin
```

- A imagem precisa ser 16:9. As caixas de cada ícone e rótulo (`ITEMS` no script) são as da imagem de referência
  (2730x1536) e são ajustadas ao tamanho dela.
- O script tira os rótulos escritos e o brilho do item marcado e completa os anéis por baixo. Só troca os pixels das
  letras antigas (com o contorno e a sombra) e do brilho, nunca a caixa inteira, e leva para dentro a diferença entre a
  imagem e os anéis medida logo em volta (as faixas de luz da ilustração): não fica emenda reta em volta dos rótulos.
  Depois recorta os ícones pelo contorno escuro e desenha os rótulos de novo (Lilita One, normal e realçado).
- Depois de atualizar o script, rode de novo com a mesma imagem: só o `fundo.bmp` muda.
- Tudo vai para `bin\hd\menu16x9`. Com essa pasta, o mod mostra o menu principal em tela cheia. Ao passar o mouse ou o
  controle sobre um item, o rótulo fica realçado e o ícone ganha brilho. Os cliques continuam indo para os itens do jogo.
- Para voltar à tela original, apague ou renomeie a pasta.

## Configuração em 16:9 a partir de uma imagem (0.15)

`config16x9.py` monta a tela "Configuração" (Controles, Vídeo, Som e Voltar) a partir de uma imagem ilustrada 16:9 com
o mesmo layout: título em cima, os três ícones lado a lado com os nomes embaixo e a mão "Voltar" no canto. A imagem é do
usuário e não vai para o repositório.

```
python tools/hd_menu/config16x9.py minha_configuracao.png C:\BBLIT2\bin
```

- É o mesmo caminho do menu principal (`build_screen` em `menu16x9.py`), com a descrição da tela em `CONFIG`: caixas
  de cada parte na imagem de referência (1344x756), o item que a imagem mostra marcado e o título.
- A imagem é ampliada 2x com o Real-ESRGAN (o mesmo modelo do `make_pack.py`, na pasta `cache`) antes de tudo.
- Os nomes, o brilho do item marcado e o título saem do fundo; o disco escuro do meio dos anéis é refeito pelo perfil
  do centro para fora (sem a luz do item marcado); o título volta redesenhado em Lilita One.
- No fundo azul escuro, os ícones são recortados pelo que não é azul (alavanca, corneta, mão) ou pelo contorno escuro
  que não é azul (a TV, que tem o brilho em volta): `cuts` na descrição da tela.
- Tudo vai para `bin\hd\config16x9` no formato do menu principal. O mod usa o pacote quando Controles, Vídeo, Som e
  Voltar são os únicos clicáveis visíveis da tela (o "Idioma" do jogo fica escondido); `[video] menu_hd=0` desliga.
- Para voltar à tela original, apague ou renomeie a pasta.

## Som em 16:9 a partir de uma imagem (0.15)

`som16x9.py` monta a tela "Som" (dentro da Configuração) a partir de uma imagem ilustrada 16:9 com o layout da tela:
título em cima, corneta no canto, painel com as barras "Música" e "Efeitos Sonoros" (com "–" e "+" de cada lado e o
puxador) e a mão "Voltar". A imagem é do usuário e não vai para o repositório.

```
python tools/hd_menu/som16x9.py meu_som.png C:\BBLIT2\bin
```

- A imagem é ampliada 2x com o Real-ESRGAN (pasta `cache`). As caixas de cada parte na referência (1344x756) ficam em
  `SOM`.
- Da barra da Música saem a faixa cheia (ponta esquerda e o miolo dourado repetido até o comprimento todo) e a vazia
  (o miolo escuro e a ponta direita), e o puxador. As duas faixas saem da mesma barra: as duas barras da imagem diferem
  2 px na altura.
- O título, os nomes, o nome do Voltar e os puxadores saem do fundo; as barras ficam com a faixa vazia por cima; o
  título e os nomes voltam redesenhados em Lilita One nas cores da imagem. O "–" e o "+" ficam no fundo, e o pacote leva
  a versão acesa deles.
- O mod desenha a faixa cheia até o volume que o jogo guarda em cada barra e o puxador na ponta; o puxador acende com a
  barra, o "–" ou o "+" dela sob o mouse ou o controle; o "–" e o "+" acendem um pouco maiores; o Voltar como no menu.
  A barra só mostra o volume, como no jogo (clicar ou arrastar nela não muda nada): o volume muda pelo "–" e pelo "+".
- Tudo vai para `bin\hd\som16x9` com um `layout.ini`. O mod usa o pacote quando as duas barras, os quatro botões
  ligados a elas e o Voltar são os únicos clicáveis visíveis da tela; `[video] menu_hd=0` desliga. Para voltar à tela
  original, apague ou renomeie a pasta.

## Controles em 16:9 a partir de uma imagem (0.15)

`controles16x9.py` monta as três telas de Controles (Jogador 1 e Jogador 2 no teclado, e o joystick) a partir de uma
imagem ilustrada 16:9 com o layout da tela:
- título em cima e o joystick no canto;
- o painel em degrau, com "Jogador configurar:" e "Tipo de controle:" (com as caixinhas) à esquerda e as ações com as
  teclas à direita;
- a mão "Voltar".

A imagem é do usuário e não vai para o repositório.

```
python tools/hd_menu/controles16x9.py meus_controles.png C:\BBLIT2\bin
```

- A imagem é ampliada 2x com o Real-ESRGAN (pasta `cache`). As caixas e as larguras dos textos na referência
  (1344x756) ficam em `CTL`.
- Do fundo saem o título, os rótulos, as opções com as caixinhas, os nomes das ações e as teclas. Ficam o painel com a
  moldura, o joystick e a mão.
- O que estava embaixo é completado pelos anéis:
  - fora do painel, com os anéis em volta;
  - dentro, com os anéis do próprio painel entre as linhas;
  - perto do centro, onde o texto cobre o anel inteiro, pelo perfil dos anéis.
- O título volta nítido no fundo. Os rótulos, as opções em três estados (marcada em azul-claro, desmarcada em branco,
  apagada em cinza), os nomes das ações (normal e dourado), as caixinhas vazia e marcada (recortadas da imagem), as
  faixas e o Voltar viram imagens à parte. Os textos têm a largura medida na imagem.
- O mod escreve as teclas que o jogo usa, guardadas do que o jogo escreve em cada linha, em Lilita One branca com
  contorno. As caixinhas seguem o menu atual.
- A faixa clara acende na linha sob o mouse. Enquanto o jogo espera a tecla nova, a linha fica dourada e o aviso do jogo
  aparece embaixo do painel. No joystick, as 9 linhas começam no topo do painel.
- O controle anda pelas caixinhas e pelo Voltar, como antes. As linhas ficam de fora: o controle vira teclas para o
  jogo, e o A gravaria a si mesmo como a tecla nova.
- `previa()` monta a tela como o mod a desenha, para conferir o pacote sem abrir o jogo.
- Tudo vai para `bin\hd\controles16x9` com um `layout.ini`. O mod usa o pacote quando as ações, as quatro opções, os
  dois rótulos e o Voltar são os da tela; `[video] menu_hd=0` desliga. Para voltar à tela original, apague ou renomeie
  a pasta.

## Vídeo em 16:9 a partir de uma imagem

`video16x9.py` monta a tela "Vídeo" (dentro da Configuração) a partir de uma imagem ilustrada 16:9 com o layout da tela:
- título em cima e a TV no canto;
- o painel com as colunas "Resolução" (seis linhas), "Renderização" e "Nível de Detalhes", cada linha com a caixinha;
- a barra do "Brilho" com "–" e "+";
- a mão "Voltar".

A imagem é do usuário e não vai para o repositório.

```
python tools/hd_menu/video16x9.py meu_video.png C:\BBLIT2\bin
```

- A imagem é ampliada 2x com o Real-ESRGAN (pasta `cache`). As caixas e as larguras dos textos na referência (1344x756)
  ficam em `VID`.
- Do fundo saem o título, os nomes das colunas, o "Brilho", as caixinhas com os nomes, a barra com o puxador e o nome do
  Voltar. Ficam a TV, a mão, o "–" e o "+". Dentro do painel, o que estava embaixo é refeito pelos anéis do próprio
  painel (o centro deles é medido ali: na arte, ele não é o mesmo dos anéis de fora). O título, os nomes das colunas e a
  barra vazia voltam nítidos no fundo.
- Ficam à parte as caixinhas vazia e marcada (recortadas da arte) e os nomes das opções, normal e marcado (amarelo-claro,
  sem halo). Também vão à parte os glifos das resoluções (0 a 9 e x), em branco, amarelo-claro e cinza, cada um inteiro
  e só com as letras. O mod escreve com eles os seis nomes, inclusive a resolução do monitor de quem joga. Ele desenha
  primeiro os glifos inteiros e depois só as letras, para o contorno de um glifo não cobrir o vizinho.
- O mod segue o que o jogo marca e esconde em cada caixinha. As resoluções que o jogo esconde ficam apagadas, em cinza
  (com a marca, se o jogo estiver nela).
- A sexta linha é a resolução do monitor (a do `native_res`, `[video]` do `bblit2fix.ini`). Ela fica marcada quando o
  jogo está nela e nenhuma resolução do jogo está marcada. Clicar nela grava essa resolução no jogo e desmarca a outra.
  Ela some com `native_res=0`, ou quando a largura da resolução do monitor é a de uma das cinco do jogo (o jogo marca
  pela largura).
- A linha sob o mouse ou o controle ganha uma faixa clara atrás, e a caixinha dela cresce 6%. O Brilho funciona como no
  Som. O controle anda por todas as linhas visíveis, pelo "–", pelo "+" e pelo Voltar.
- `previa()` monta a tela como o mod a desenha, para conferir o pacote sem abrir o jogo.
- Tudo vai para `bin\hd\video16x9` com um `layout.ini`. O mod usa o pacote quando os itens são os da tela; `[video]
  menu_hd=0` desliga. Para voltar à tela original, apague ou renomeie a pasta.

## Tela de carregar em 16:9 a partir de uma imagem (0.15)

`carregar16x9.py` monta a tela "Carregar Jogo" a partir de uma imagem ilustrada 16:9 com o layout da tela: título em
cima, painel de vidro escuro com a lista de jogos salvos (a linha escolhida em dourado, com a cenoura), setas para rolar
e os botões Voltar, Suprimir e Carregar. A imagem é do usuário e não vai para o repositório.

```
python tools/hd_menu/carregar16x9.py minha_tela.png C:\BBLIT2\bin
```

- As caixas de cada parte (`BOXES` no script) são as da imagem de referência (1344x756) e são ajustadas ao tamanho dela.
- O script tira título, linhas, faixa, cenoura, setas e rótulos; fora do painel completa os anéis, dentro refaz o vidro
  a partir dos próprios anéis escurecidos. O fundo é ampliado 2x com o Real-ESRGAN (o mesmo modelo do `make_pack.py`,
  na pasta `cache`) e a borda do painel é redesenhada nítida.
- Recorta os ícones e a cenoura e desenha título, rótulos (normal, realçado e o "Suprimir" apagado), setas (normais e
  apagadas) e a faixa da linha escolhida.
- Tudo vai para `bin\hd\carregar16x9` com um `layout.ini` (posições em pixels do fundo). As linhas da lista são do
  próprio jogo; o mod as escreve em Lilita One no painel. O painel tem as 10 linhas que a lista do jogo mostra
  (`LIST_ROWS`); a letra, a faixa e a cenoura seguem a altura da linha. Com um pacote de menos linhas que a lista do
  jogo, o mod fica no desenho normal e pede no log para gerar o pacote de novo.
- Para voltar à tela original, apague ou renomeie a pasta.

