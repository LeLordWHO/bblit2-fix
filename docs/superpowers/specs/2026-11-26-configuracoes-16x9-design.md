# Tela "Configuração" em 16:9 (no estilo do menu principal novo)

Pedido do Night (26/11, 09:14), com a arte 2 (1344x756, JPEG, a maior que ele consegue gerar): a tela de
Configuração do menu inicial no mesmo estilo do menu principal 16:9. Na arte: anéis azuis concêntricos com luz no
meio, título "Configurações" em cima (amarelo-laranja com contorno marrom), três ícones lado a lado (alavanca
"Controles", TV "Vídeo", corneta "Som") com os nomes embaixo, e a mão "Voltar" no canto de baixo à esquerda. A arte
mostra o "Vídeo" marcado: nome amarelo claro e brilho atrás da TV, sem halo em volta do nome. Aprovado por ele em 26/11
às 09:29 ("Pode"). A arte não vai para o repositório.

## Intenção

Depois do menu principal e da tela de carregar, a de Configuração é a próxima que o jogador vê a partir do início e
hoje destoa: anéis escuros do jogo, ícones antigos e nomes vermelhos. O Night quer todas as telas do início com a mesma
cara de remaster 2D ilustrado.

## Objetivos

- A tela inteira em 16:9 na resolução do monitor, com os ícones e nomes da arte, nítidos (o fundo ampliado 2x).
- O item sob o mouse ou o controle realçado como o "Vídeo" da arte: nome amarelo claro (sem halo), brilho atrás do
  ícone e ícone um pouco maior, igual ao menu principal.
- Mouse, teclado e controle funcionam como hoje: o jogo continua decidindo tudo; o mod só desenha e traduz o ponto.

## Fora do escopo

- As telas de dentro (Controles, Vídeo, Som) e as opções da pausa: continuam como estão (próximos passos).
- O item "Idioma" que o jogo tem escondido nessa tela: continua escondido.
- Animações.

## Anti-objetivos

- Halo ou mancha clara em volta dos nomes (o Night reclamou disso no menu principal em 26/11).
- Retângulos ou marcas no fundo onde estavam os nomes e o brilho da arte.
- Qualquer mudança no que a tela faz.

## A tela no jogo (log de 26/11, 09:25)

Menu 1 do frontend, 5 itens, todos tipo 4 (imagem com nome), achados pelo nome como no menu principal:

| Item | Retângulo no jogo (640x480) | Visível (+0xac) |
|---|---|---|
| `Controles` | 77,190 110x141 | 1 |
| `Vídeo` (cp1252 `V\xedeo`) | 270,190 117x141 | 1 |
| `Som` | 441,190 151x141 | 1 |
| `Idioma` | 645,485 0x0 | 0 |
| `Voltar` | 35,375 77x64 | 1 |

O `m16_match` do menu principal já aceita essa tela: cada item do pacote acha um item tipo 4 visível com o mesmo nome e
nenhum outro clicável está visível (o Idioma tem +0xac = 0).

## Abordagens

| | Escolhida | Descartadas |
|---|---|---|
| Mod | O código do menu principal (`m16_*`) passa a aceitar vários pacotes: `hd\menu16x9` e `hd\config16x9`, cada um com o mesmo formato de `layout.ini` e as mesmas imagens; vale o pacote cujos itens são os únicos clicáveis visíveis da tela | Um módulo novo como o da tela de carregar: repetiria ~300 linhas que já fazem exatamente isso |
| Script | `config16x9.py` com a descrição da tela (caixas da arte, item marcado, título) e o mesmo caminho do `menu16x9.py`, que vira uma função para qualquer tela desse tipo | Copiar o `menu16x9.py`: duas cópias do mesmo caminho para manter |
| Fundo | A arte ampliada 2x com o Real-ESRGAN (o mesmo modelo e cache do `carregar16x9.py`, na máquina, nada vai para fora) antes de tirar nomes, brilho e título | Usar a arte em 1344x756: em 1440p ficaria mole |
| Título | Tirado do fundo e redesenhado em Lilita One no fundo, na posição e nas cores da arte (nítido) | Deixar o da arte ampliado: letras moles; desenhar pelo mod: o pacote de menu não tem título e não precisa |

## Como funciona

**Script (`tools/hd_menu/config16x9.py`)**, a partir da arte do Night:

1. Amplia a arte 2x (Real-ESRGAN; nos testes, Lanczos).
2. Com as caixas da arte (na escala da referência 1344x756, ajustadas ao tamanho da imagem): acha o centro dos anéis,
   tira os quatro nomes, o brilho em volta da TV e o título, completando os anéis por baixo (o mesmo polar + diferença
   local do menu principal).
3. Redesenha o título "Configurações" em Lilita One no lugar dele, com o degradê e o contorno da arte.
4. Recorta os quatro ícones pelo contorno, faz o brilho de cada um e desenha os nomes normal (laranja) e realçado
   (amarelo claro, mesmo desenho, sem halo), com a mesma altura de letra para os quatro.
5. Grava em `bin\hd\config16x9\` o `fundo.bmp`, `icone_N`, `brilho_N`, `rotulo_N`, `rotulo_N_hl` e o `layout.ini` no
   formato do menu principal (nomes dos itens em cp1252, como o jogo escreve).

O `menu16x9.py` passa a ser essa mesma função com a descrição do menu principal; o pacote do menu principal sai igual.

**Mod**, com a pasta presente:

- Lê os pacotes que existirem (`menu16x9`, `config16x9`). A cada quadro de menu, usa o primeiro cujo `m16_match` aceita
  a tela; a escolha é uma conta pura (`menu16.c`) com teste.
- Desenho, realce, mouse e controle são os do menu principal, com os dados do pacote em uso. As imagens já no tamanho
  da janela ficam guardadas por pacote (trocar de tela não refaz as contas).
- Sem a pasta, ou se a tela não bater com o pacote, fica o desenho de hoje. O `[video] menu_hd` (o mesmo do menu
  principal) liga e desliga os dois.

## Restrições

- Nada do jogo nem da arte no repositório; o pacote fica na pasta do jogo.
- O jogo por dentro não muda (só desenho e tradução de ponto, como no menu principal).
- O Real-ESRGAN roda localmente (cache `tools/hd_menu/cache`), como no `carregar16x9.py`.
- Referência: o PC do Night (RTX 3080, 2560x1440).

## Decisões do Claude (o Night pode trocar)

- Título redesenhado (nítido) em vez do ampliado da arte; cores tiradas da arte.
- Luz do meio: os raios claros fracos que saem da TV pelo disco de dentro ficam no fundo (são parte da luz do centro
  dos anéis, como no menu principal); sai só o brilho amarelo colado na TV (o mesmo `glow_mask` do menu principal).
  Se, com outro item realçado, a TV ainda parecer marcada, o disco de dentro pode ser refeito por um perfil do centro
  para fora (perto do centro a TV cobre quase todos os ângulos e o polar não tem de onde copiar).
- O "Idioma" escondido fica fora do pacote; se um dia o jogo o mostrar, a tela volta ao desenho normal (o match pede
  que nenhum outro clicável esteja visível).
- O ícone realçado cresce 6% e ganha brilho, como no menu principal (a arte mostra o brilho, não o tamanho).

## Fica com quem implementar

- As caixas exatas de cada parte na arte (medidas na imagem, como as do menu principal).
- As cores do título (amostradas na arte) e a altura de letra comum dos nomes.
- Como o código do mod guarda os pacotes (vetor de estruturas no lugar das globais `g_m16*`).
