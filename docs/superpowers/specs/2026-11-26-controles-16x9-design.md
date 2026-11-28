# Tela "Controles" em 16:9 (teclas e caixas vindas do jogo)

Pedido do Night em 26/11, 20:37 ("Pode seguir com a tela dos controles"), com a arte de Controles (1344x756, JPEG)
que ele mandou junto com as de Som e Carregar Jogo. A arte tem:
- anéis azuis e o título "CONTROLES" laranja em cima;
- o joystick vermelho sobre a borda de cima, à esquerda;
- um painel azul-escuro de moldura dourada, em forma de "degrau": uma parte esquerda mais baixa e outra direita mais alta;
- à esquerda do painel, "Jogador configurar:" (Jogador 1 / Jogador 2) e "Tipo de controle:" (Teclado / Joystick),
  com caixinhas;
- à direita, as 13 ações em laranja com as teclas em branco;
- a mão "Voltar" embaixo, à esquerda.

A proposta foi aprovada por ele em 26/11, às 21:12 ("Sim"). A arte não vai para o repositório. Faz parte do B8 (menus
com arte nova, em 16:9).

## Intenção

Depois do menu principal, da Configuração, do Som e do Carregar Jogo, falta a última tela de dentro da Configuração que
o Night redesenhou. Como na de Carregar, a tela tem partes que mudam e vêm do jogo:
- as teclas (cada jogador pode trocar as suas);
- qual jogador e qual tipo de controle estão marcados;
- o momento em que o jogo espera uma tecla nova.

## Objetivos

- **As três telas** de Controles do jogo com a cara da arte, em 16:9 na resolução do monitor:
  - Jogador 1 no teclado (menu 2);
  - Jogador 2 no teclado (menu 5);
  - Jogador 1 no joystick (menu 6).

  As caixinhas trocam entre elas, como hoje. Se só uma tivesse a arte, marcar "Jogador 2" voltaria ao visual antigo.
- **Ações e teclas iguais às do jogo, nítidas em Lilita One, nas cores da arte**:
  - teclas: as que o jogo escreve ("UP", "NUM 8", "B1", "Q + W"…);
  - ações: em laranja;
  - opção marcada: em azul-claro, com o "✓" vermelho na caixinha;
  - opção desmarcada: em branco;
  - opção que o jogo não deixa escolher (Joystick do Jogador 2): apagada.
- **Realce**:
  - linha sob o mouse ou o controle: uma faixa clara, como na lista de Carregar Jogo;
  - caixinhas e Voltar: acendem como nas outras telas.
- **Enquanto o jogo espera a tecla nova**: a linha fica em dourado e o aviso do jogo ("Configure uma tecla ou clique em
  Voltar para cancelar!") aparece embaixo do painel, em Lilita One.
- **Joystick**: as 9 linhas sobem para o topo do painel, sem o buraco das 4 de andar.
- **Controle do Xbox**: como hoje, anda pelas caixinhas e pelo Voltar, agora nos lugares do desenho. Decisão do Night
  (26/11, 21:19): as linhas ficam fora da navegação do controle. O controle vira teclas para o jogo (o A vira a tecla de
  pular e o Enter; o direcional vira as setas), e o A que começasse a troca seria gravado como a tecla nova. Para trocar
  uma tecla, clica-se na linha com o mouse e aperta-se a tecla; na tela do Joystick, o botão do controle.
- **Por dentro nada muda**: o mod só desenha e traduz o mouse e o controle; quem troca as teclas e salva continua sendo
  o jogo.

## Fora do escopo

- Mudar o que a tela faz: troca de tecla, jogadores, tipos de controle, onde o jogo guarda a configuração.
- Mostrar os botões do controle do Xbox no lugar das teclas.
- As telas de Vídeo e Idioma, e as opções da pausa.

## Anti-objetivos

- Uma tecla diferente da que o jogo usa, ou uma caixinha marcada diferente da que vale.
- Texto da arte ampliado (letras moles), marcas no painel onde ficavam os textos da arte, halo em volta dos nomes.
- O jogo deixar de receber um clique que hoje recebe (cada linha, caixinha e o Voltar continuam clicáveis).

## A tela no jogo

Fontes: o log de 26/11 entre 21:07 e 21:09, com as três telas abertas pelo Claude no PC do Night, e o
`data\menu.men`.

Os três menus têm três painéis cada (descritor do menu → `+0x18` próximo painel; itens em `+8`; `+0x10` = item sob
o ponteiro do jogo, por painel). Os retângulos estão em pixels do jogo (640x480).

**Painel 0: as ações.**
- **Teclado** (menus 2 e 5), 18 itens:
  - item 0: o logo (tipo 4, `xxx`, 42,23 106x127, `+ac=0`);
  - itens 1–10: as ações, tipo 5, x=260, largura 350. Correr (y 50), Recuar (80), Esquerda (110), Direita (140),
    Saltar (170), Chutar (200), Ponta dos pés / Careta (230), Chamar Herói (260), Mudar de Herói (290), Ação (320).
    Altura 20; 25 nas duas últimas. Todas com `+ac=1`;
  - item 11: "Visão Primeira Pessoa" (tipo 5, 260,350 440x40, `+ac=0`: não é clicável, as teclas são as das
    câmeras);
  - itens 12, 13 e 14: as teclas dessa linha. Item 12 `xxx` (500,350 70x35), item 13 `+` (575,350 25x35),
    item 14 `xxx` (590,350 120x35). Todos `+ac=0`;
  - itens 15 e 16: Câmera para a esquerda (y 380) e Câmera para a direita (y 410), tipo 5, `+ac=1`. O `+0xe8` deles
    aponta para o item 12 e para o item 14;
  - item 17: Voltar (tipo 4, 35,375 77x64, `+ac=1`).
- **Joystick** (menu 6), 14 itens: o logo; Saltar a Ação (y 170 a 320); Visão Primeira Pessoa e os itens 8, 9 e 10
  das teclas dela (o `+` tem altura 0); as duas câmeras; e o Voltar.

**Painel 1:**
- "Jogador configurar:" (tipo 3, 5,150 110x26);
- "Jogador 1" (tipo 1, 60,180 110x26);
- "Jogador 2" (tipo 1, 60,210);
- "Tipo de controle:" (tipo 3, 5,260).

**Painel 2:** "Teclado" (tipo 1, 60,290 125x30) e "Joystick" (tipo 1, 60,320). No menu 5, o "Joystick" tem `+ac=0`
e o jogo o escreve em cinza: o Jogador 2 não tem joystick.

**Caixinhas.** Os itens tipo 1 apontam todos para o mesmo `+0xe8` (`0x638ce0`), então o estado da caixinha não está
no item. O menu diz qual vale:
- menu 2: Jogador 1 + Teclado;
- menu 5: Jogador 2 + Teclado;
- menu 6: Jogador 1 + Joystick.

**Nomes exatos** (cp1252, `+0x2c` dos itens e `data\menu.men`, iguais nos três menus):
- ações: `Correr`, `Recuar`, `Esquerda`, `Direita`, `Saltar`, `Chutar`, `Ponta dos pés / Careta`, `Chamar Herói`,
  `Mudar de Herói`, `Ação`, `Visão Primeira Pessoa`, `Câmera para a esquerda`, `Câmera para a direita`;
- rótulos: `Jogador configurar:` e `Tipo de controle:`;
- opções: `Jogador 1`, `Jogador 2`, `Teclado`, `Joystick`;
- botão: `Voltar`.

**Textos.** O jogo escreve tudo com `DrawTextA` (o mod já intercepta para as letras em alta resolução):
- nome de cada ação: alinhado à esquerda, no retângulo do item;
- tecla: alinhada à direita até x=610, na faixa de y do item;
- linha da visão: "Q" alinhado à direita em 500–570, "+" em 575–600 e "W" à esquerda em 590–710;
- teclas das câmeras: alinhadas à direita.

**Esperando a tecla.**
- Ao clicar numa ação, a tecla dela passa a ser escrita em roxo.
- Embaixo aparece, em verde, "Configure uma tecla ou clique em Voltar para cancelar!" (y 460–480, por cima do
  rótulo do Voltar).
- Clicar no Voltar cancela e volta para a Configuração.
- A tecla simulada pelo Claude não chegou ao jogo. O fim da troca (a tecla nova escrita de volta) ainda não foi
  visto; o Night confere no teste.

**Realce.** Hoje o jogo não muda a cor de uma linha sob o mouse.

**Controle.** O `fe_collect` do mod só junta os itens dos tipos 0, 1, 4 e 7; as linhas (tipo 5) ficam de fora.

## Abordagens

| | Escolhida | Descartadas |
|---|---|---|
| Teclas | Guardar o texto que o jogo escreve em cada linha (no gancho do `DrawTextA`, pela posição e pelo alinhamento), como a lista de Carregar Jogo | Ler o código da tecla na memória e chamar a função de nome do jogo: exige mapear a configuração e a função, sem ganho visível |
| Caixinhas | Pelo número do menu (2, 5 ou 6) e pelo `+ac` de cada opção | Achar um campo de estado: o item não guarda o estado (o `+0xe8` é comum a todos) |
| Esperando a tecla | O aviso do jogo na tela e a cor da tecla dessa linha diferente da das outras | Achar a variável de espera do jogo: mais engenharia reversa para o mesmo resultado |
| Painel | O da própria arte (forma em degrau, anéis aparecendo por trás), ampliado 2x, com os textos e as caixinhas tirados | Desenhar o painel no mod: a forma e a moldura não ficariam iguais |
| Textos fixos (título, rótulos, opções nos três estados, nomes das ações no normal e em dourado) | Gerados pelo script em alta resolução, com o contorno da arte. O mod confere se os nomes do pacote são os dos itens do jogo | Escrever no mod em tempo real: dá, mas sem o contorno grosso da arte |
| Mod | Módulo novo no padrão de Carregar e Som (`src/ctl16.c/.h` com as contas puras e testes, desenho no DIB pelo `bbfix.c`) com os helpers `m16_*` | Encaixar num módulo existente: nenhum conhece linhas com tecla e caixinhas |

## Como funciona

**Script `tools/hd_menu/controles16x9.py`** (a partir da arte do Night, reaproveitando `som16x9`, `carregar16x9` e
`menu16x9`):

1. Amplia 2x (Real-ESRGAN local; Lanczos nos testes).
2. Tira do fundo os textos e as caixinhas: título, rótulos, opções, nomes das ações e teclas. O que estava por baixo
   é completado com os anéis e o tom do painel em volta. Ficam no fundo o painel com a moldura e o joystick.
3. Desenha no fundo o título "CONTROLES" nítido.
4. Gera, em alta resolução e nas cores da arte:
   - os dois rótulos;
   - cada opção em três estados (marcada, desmarcada e apagada);
   - a caixinha vazia e a marcada (recortadas da arte);
   - o nome de cada uma das 13 ações no normal e em dourado;
   - a faixa clara da linha e a dourada;
   - o Voltar: ícone, brilho, nome normal e realçado.
5. Grava `bin\hd\controles16x9\` com as imagens e o `layout.ini`. No layout ficam, em pixels do fundo:
   - as 13 vagas de linha;
   - o começo dos nomes e o fim das teclas;
   - a altura da letra da tecla;
   - as caixas das opções e dos rótulos;
   - o Voltar;
   - o lugar do aviso;
   - os nomes do jogo que cada imagem representa (cp1252).

**Mod**, com a pasta presente e um dos menus 2, 5 ou 6 na tela (as contas puras em `ctl16.c`, com testes):

- **Reconhece a tela pelos itens:**
  - as ações tipo 5 com os nomes do pacote (13 no teclado, 9 no joystick);
  - as quatro opções tipo 1;
  - os dois rótulos tipo 3;
  - o Voltar tipo 4.

  Nenhum outro clicável visível. Senão, fica o desenho de hoje.
- **Teclas:** cada `DrawTextA` desse menu que cai na faixa de y de uma ação e não é o nome dela fica guardado como a
  tecla daquela linha. Na linha da visão, junta as três partes ("Q + W"). A cor de cada tecla também fica guardada.
  Ao trocar de menu, tudo se apaga até o jogo escrever de novo.
- **Esperando a tecla:** o aviso fica guardado enquanto o jogo o escreve. A linha esperando é a única cuja tecla não
  está na cor das outras.
- **Desenho:**
  - o fundo;
  - nas vagas, em ordem, as ações do menu (as do joystick a partir da 1ª vaga);
  - para cada linha: a faixa clara se estiver sob o ponteiro; a faixa e o nome dourados se estiver esperando; senão,
    o nome normal;
  - a tecla em Lilita One branca, com contorno escuro, alinhada ao fim da vaga;
  - os rótulos;
  - as opções no estado do menu;
  - o Voltar;
  - o aviso, quando houver.
- **Mouse:** um ponto numa vaga com ação clicável, numa opção ou no Voltar vira o centro do item correspondente do
  jogo. Fora deles, vira um ponto vazio (como nas outras telas).
- **Controle:** as opções e o Voltar, como hoje (o `fe_collect` continua sem o tipo 5), com os retângulos trocados
  pelos do desenho (como `l16_fe_fix`).
- `[video] menu_hd=0` desliga, como os outros pacotes.

## Restrições

- Nada do jogo nem da arte no repositório; o pacote fica na pasta do jogo.
- O jogo por dentro não muda: o mod só lê, desenha e traduz o ponto.
- Real-ESRGAN local.
- O Night está na jogada completa do B1: a DLL e o pacote só vão para o PC dele quando ele pausar ou terminar. Antes
  disso, testes automáticos e prévias geradas aqui.

## Decisões do Claude (o Night pode trocar)

- "Visão Primeira Pessoa" não acende sob o mouse nem entra na navegação, porque o jogo não deixa clicar nela. As
  teclas dela aparecem como "Q + W".
- O "Joystick" apagado do Jogador 2 usa a opção em cinza e a caixinha mais fraca, e não acende.
- O rótulo de uma opção sob o ponteiro fica um pouco mais claro, sem mudar de cor.
- O aviso de espera fica centralizado embaixo da parte direita do painel. Se não couber, fica centralizado na tela,
  abaixo do painel.
- No joystick, as vagas de baixo (10 a 13) ficam vazias.

## O que falta confirmar no jogo (antes ou durante o código)

- **Cor da tecla esperando:** a cor exata e se o jogo reescreve só a linha ou todas ao trocar. O mod registra a cor no
  log com `debug=1`.
- **Se o aviso some sozinho** quando a tecla nova chega. Se não sumir, a espera termina quando a cor da tecla volta ao
  normal.
- **A troca de tecla de verdade:** o Night testa (a tecla simulada daqui não chegou ao jogo).

## Fica com quem implementar

- As caixas exatas na arte, medidas na imagem. Aproximadas, em pixels da arte:
  - título: 520,15–822,70;
  - joystick: 245,42–375,222;
  - painel: parte esquerda 138,175–500,605; parte direita 500,82–1206,718;
  - "Jogador configurar:": 176,252–490,290;
  - Jogador 1: caixinha 226,300–252,325, texto 262,300–415,338;
  - Jogador 2: 226,345–418,385;
  - "Tipo de controle:": 176,425–438,463;
  - Teclado: 226,470–383,510;
  - Joystick: 226,518–395,557;
  - mão: 235,605–330,685;
  - Voltar: 224,708–326,745;
  - nomes das ações: a partir de x 578, centros em y ≈ 117 + 47,3·n (n = 0..12);
  - fim das teclas: x ≈ 1128.
- As cores dos textos, amostradas na arte.
- Como desenhar o contorno escuro da tecla em tempo real (GDI) sem ficar diferente demais dos nomes gerados pelo
  script.
