# HUD novo: barra do poder com moldura (0.15.1)

Parte da 0.15.1, que o Night prefere lançar só com o HUD completo. A 0.15.1 junta três coisas:
- o pool de nós maior (ramo `pool-nos`, já feito; falta o teste em VICA01 passando de 605 nós);
- o HUD piscando ao levar dano: defeito dos quadros extras (suavização para 144 fps). Confirmado pelo Night em 28/11: com o F3 (quadros extras desligados) o HUD fica certo. A correção vem **antes** desta barra, num ramo próprio, e este trabalho parte dela;
- **a barra do poder com moldura**, assunto deste documento.

## Intenção

Em VICA01 apareceu uma segunda barra debaixo da barra de vida do Pernalonga. É a energia de um poder novo (a armadura): o poder só pode ser usado enquanto essa energia durar.

No HUD novo da 0.15 essa barra aparece "pelada": só a faixa colorida, cortada em 6 partes como se fosse vida, sem moldura. O Night quer que ela faça parte do HUD novo, com moldura no mesmo estilo da barra de vida.

- **Metas:**
  - moldura própria para a barra do poder do Pernalonga e do Taz;
  - preenchimento próprio, para não confundir com a vida;
  - o comportamento continua o do jogo: posição, deslize de entrada e saída do HUD, pausa, escurecimento, quanto enche e esvazia.
- **Fora da meta:**
  - contadores, números e ícones 3D (cenoura, moeda, claquete): ficam como estão;
  - a terceira barra do jogo (registro `0x4cf1c8`, dono 28, máximo 128, largura 88, sprite 1): não se sabe ainda o que é e não usa o preenchimento da vida.
- **Anti-metas:**
  - HUD maior que o de hoje, tapando a fase;
  - moldura vazia aparecendo quando não há poder (por exemplo, nas fases antes do poder existir);
  - a moldura piscar junto com o dano;
  - qualquer imagem do jogo no repositório: a arte é gerada no PC do jogador, como o resto do pacote.

## O que o jogo faz (lido no `bblit2.exe`)

**Registros das barras.** São dados estáticos de 16 bytes; a word +2 é alterada em tempo de execução. Campos:
- byte +0: posição;
- byte +1: dono (1 = Pernalonga, 3 = Taz);
- word +2: largura mostrada;
- byte +7: x;
- byte +8: y;
- byte +9: valor máximo;
- byte +0xA: largura máxima;
- byte +0xB: sprite do preenchimento.

| Registro | Barra | Valor lido de | Máx. valor | Largura máx. | y | Sprite |
|---|---|---|---|---|---|---|
| `0x4cf1a8` | vida do Pernalonga | `[obj+0x3c]` | 6 | 80 | 0x16 | 0x0d |
| `0x4cf1d8` | poder do Pernalonga | byte `[0x4d294d]` | 240 | 80 | 0x1f | 0x0d |
| `0x4cf1b8` | vida do Taz | `[obj+0x3c]` | 6 | 80 | 0x18 | 0x0e |
| `0x4cf1e8` | poder do Taz | byte `[0x4d294e]` | 240 | 80 | 0x21 | 0x0e |

**Como a largura anda.** A rotina `0x4627b0(registro, valor, …)` calcula o alvo como `valor × largura máx. / valor máx.`. A largura mostrada (word +2) anda 1 por chamada até esse alvo. O valor -1 quer dizer "ainda não iniciada".

**O que isso implica:**
- A barra do poder **cheia tem a mesma largura da vida** (80 da base). O 240 é o valor, não o comprimento. A escolha do Night ("mesmo comprimento da vida, enchendo proporcionalmente") já é o que o jogo faz, então não é preciso esticar nada.
- O poder de cada personagem usa **o mesmo sprite de preenchimento da vida dele**: no PC, `16463c6abc682e5c` (Pernalonga) e `6da516a4789678d7` (Taz). Ele fica **9 unidades da base abaixo** da vida: 54 px em 1440 (medido na captura de VICA01 com o poder; uma conta de 52,5 px na revisão deixou a ponta azul 1,5 px acima da faixa do jogo).
- Cada elemento do HUD tem um nó do jogo na tabela `0x4d6140`, indexada pelo byte +0 do registro: vida do Pernalonga 0, poder do Pernalonga 4, vida do Taz 2, poder do Taz 5. O nó é a "peça" que a primitiva de sprite recebe em 0x464bae (1º argumento = nó + 8). (Acréscimo da implementação.)
- As silhuetas originais (`6153c0570df99ae9`, `3ff28889dc2f9625`) só têm a moldura da vida. No jogo original, o poder é só a faixa, sem moldura.

**Medidas na captura de VICA01** (2560x1440, `bblit2_20261128_143421_712.bmp`):
- preenchimento da vida: y 241–273 da tela;
- preenchimento do poder: y 294–325;
- os dois vão de x 579 a 875.

## Abordagens

1. **Moldura presa à silhueta, visível só com poder; preenchimento azul trocado pelo mod (escolhida pelo Night).**
   - O gerador do pacote cria a moldura e o preenchimento azul.
   - O mod reconhece o preenchimento do poder pela posição e troca a textura dele.
   - A moldura é uma peça a mais, desenhada pelo mod presa à silhueta, como o medalhão. Assim desliza, pausa e escurece junto com o HUD.
   - Ela aparece enquanto a largura mostrada do poder (word +2 do registro) for maior que 0. Por isso não depende do piscar do preenchimento.
2. **Moldura desenhada dentro da textura da silhueta.** Quase sem código, mas a moldura vazia apareceria sempre (anti-meta). Descartada.
3. **O mod desenha a barra inteira lendo a memória.** Teria que recriar deslize, pausa e piscar, justamente o que o HUD novo da 0.15 evitou. Descartada.

## Como fica (aprovado pelo Night sobre a imagem `segunda_barra_opcoes.png`, versão A1)

**Comprimento:** o da barra de vida. O poder cheio ocupa a mesma largura que a vida cheia, e a ponta de fora termina na mesma altura da ponta da vida.

**Moldura:**
- o mesmo estilo da moldura da vida: cápsula com borda dourada com brilho, contorno escuro e interior escuro;
- ponta redonda do lado de fora; a ponta de dentro some atrás do medalhão;
- **sem divisórias**;
- **mais fina que a da vida**: o interior tem cerca de 3/4 da altura do preenchimento da vida (na captura, cerca de 23 px contra 31 px), com as bordas da mesma grossura da vida;
- centrada na linha do preenchimento do poder.

**Preenchimento:**
- degradê **azul** (A1): azul mais escuro na ponta do medalhão até ciano na ponta de fora, como a vida vai do vermelho ao amarelo;
- o mesmo brilho em cima da vida;
- **sem divisórias** (o poder não é contado em pontos);
- no Taz, espelhado, com o azul escuro do lado do medalhão dele.

**Corte:** o mesmo da vida. O PC estica a textura inteira na largura mostrada; o mod corta na largura, ancorado do lado do medalhão (o Taz à direita). A cheia é 79 × sx, como já está em `fill_crop`.

**Altura do preenchimento:** a textura azul `q_` já traz a faixa com 3/4 da altura visível, centrada, e é transparente em cima e embaixo. O mod não muda a geometria do jogo nem a dos quadros extras. (Mudança feita no plano, no lugar de reduzir o quad.)

**Começo da barra, junto ao medalhão (escolha do Night: opção b, imagem `barra_poder_inicio.png`).**
- O jogo começa o preenchimento do poder no mesmo x da vida: registros `0x4cf1a8`/`0x4cf1d8` com x 57 no Pernalonga, e x 3 nos dois do Taz, ancorados à direita.
- Como a linha do poder fica 54 px (em 1440) abaixo da linha da vida, a borda do medalhão ali já recuou. Sobra um vão de uns 20 px entre o medalhão e o começo do azul.
- A arte da moldura `p_` traz uma **ponta azul fixa**: o interior da moldura, de baixo do medalhão até o começo da faixa do jogo, já vem pintado com a cor do começo do degradê (o azul escuro), com o mesmo brilho. Assim o azul sai de baixo do medalhão, como na montagem aprovada.
- Custo aceito pelo Night: com o poder quase no fim, essa ponta continua lá, e a barra parece um pouco mais cheia do que está.
- Com o poder em 0 o jogo esconde o preenchimento (`0x462c6c`) e a moldura some junto, então a ponta nunca aparece sozinha.

**Descida contínua (pedido do Night no teste):** o jogo mostra a largura do poder em unidades inteiras (0..80) a partir do valor (0..240); ao gastar, a barra desce em degraus de 3,75 px a cada ~0,2 s. O mod desenha a largura pelo valor (com a fração) e a aproxima no tempo (80 ms), mudando só a ponta de fora do preenchimento; enchendo ou esvaziando de uma vez, segue a largura do jogo.

**O que fica do jogo:** a posição, quanto enche e esvazia, o deslize do HUD, a pausa, o escurecimento e o piscar do preenchimento (se o jogo fizer o poder piscar, ele continua piscando dentro da moldura parada).

**Configuração:**
- vale com o HUD de medalhões (pacote em `hd\hud\medalhao`, como na 0.15; a chave `[hud] style` não existe mais);
- sem as peças novas no pacote (as duas: moldura e preenchimento), a barra do poder fica como hoje;
- o reconhecimento usa as chaves dos sprites dos quadros extras; com `fps=30` e o contorno desligado (sem chaves), a barra do poder também fica como hoje.

## Peças novas no pacote (`tools/hd_menu/hud_medalhao.py`)

O pacote é gerado no PC do jogador a partir das texturas exportadas e não vem com o mod. Seguindo o padrão do medalhão (`m_<hash da silhueta>.bmp` + `.txt`), são duas peças por personagem:

- **Moldura do poder:** `p_<hash da silhueta>.bmp`, com um `.txt` de posicionamento (por exemplo, retângulo em frações do quad da silhueta já alargado, deslocamento vertical em relação à linha da vida). O formato exato do `.txt` fica para o construtor.
- **Preenchimento do poder:** `q_<hash do preenchimento>.bmp`, 512x32 como o da vida (4x de 128x8), mesma faixa U0..U1 e as mesmas 3/4 de cima visíveis (`FILL_QH`).

Os nomes `p_`/`q_` são uma sugestão; o construtor pode escolher outros, desde que não colidam com assinaturas do jogo.

## No mod (`src/bbfix.c`, HUD novo)

- **Reconhecer o preenchimento do poder pela peça do jogo.** O sprite cuja peça é o nó da barra do poder (tabela `0x4d6140`, posições 4 e 5) marca as posições do pool que desenha; a marca segue com cada vértice, também nos quadros extras. (A primeira versão reconhecia pela posição em relação à silhueta; a revisão mostrou que erra quando o HUD recolhe, com os quadros extras e sem limite de distância.)
- **Trocar a textura** do quad do poder pelo `q_…` e aplicar o corte de sempre.
- **Desenhar a moldura** (com a ponta azul) no `glEnd` da silhueta do mesmo personagem, **antes do medalhão**, presa ao quad dela. Assim o medalhão fica por cima da ponta de dentro, e o preenchimento do poder vem por cima da moldura. Ela só é desenhada quando a word +2 do registro do poder é maior que 0 e diferente de -1.
- Seguir as mesmas regras do medalhão para cor (escurecimento e pausa), sombra do HUD e ordem de desenho.

## Verificação

**Testes em Python (`tools/hd_menu/test_hud_medalhao.py`):**
- tamanho 4x das duas peças;
- transparência fora da cápsula;
- nenhuma divisória;
- degradê azul na direção certa e espelhado no Taz;
- interior com ~3/4 da altura do preenchimento da vida;
- ponta de fora alinhada com a da moldura da vida.

**Testes em C (funções puras):**
- reconhecer vida e poder pela posição, com a vida presente e ausente;
- visibilidade da moldura pela largura mostrada (-1, 0, >0);
- posição da moldura a partir do quad da silhueta;
- redução da altura em volta do centro.

**No jogo (Night):**
- em VICA01, poder ativo: moldura e preenchimento azul;
- poder acabando: a moldura some quando a barra zera;
- entrada e saída do HUD;
- pausa;
- levar dano com o poder ativo;
- os dois personagens na tela;
- `style=0` igual a hoje;
- uma fase sem poder sem nada novo.

## Riscos e perguntas em aberto

- **Interpolação para 144 fps:**
  - O mod identifica as peças do HUD pela ordem de desenho (local da chamada e ocorrência). Quando uma peça some (o piscar do dano, ou o poder aparecendo e sumindo), as seguintes trocam de par, e os quadros extras emendam peças diferentes. É o "bloco" amarelo-rosa.
  - A correção disso é feita **antes**, num ramo próprio (diagnóstico e desenho próprios). Este trabalho parte dela, e a regra de reconhecer o poder deve ser conferida contra a identificação nova das peças.
  - Sem essa correção, a anti-meta "a moldura não pisca com o dano" não dá para garantir.
- **Largura 0:** o jogo esconde o nó do preenchimento quando a largura chega a 0 (`0x462c6c`), então não desenha uma faixa vazia.
- **`[0x4d294d]` é do Pernalonga** e `[0x4d294e]` é do Taz, pelo código. O mod não precisa desses bytes: usa a word +2 dos registros.
- **Cores do A1:** de (20,70,200) na ponta do medalhão a (110,215,255) na ponta de fora, como em `segunda_barra_opcoes.png`; o construtor pode ajustar para combinar com o acabamento do gerador.
- **O pacote precisa ser regerado** no PC do Night (e de quem usar) para ter as peças novas. As notas da 0.15.1 devem dizer isso.
