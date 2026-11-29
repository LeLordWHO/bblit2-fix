# Tela "Vídeo" em 16:9 (caixinhas do jogo, linha da resolução do monitor, Brilho)

Pedido do Night (28/11, 22:27) com a arte do Vídeo (1344x756, JPEG): "Ultima imagem que falta refazer do menu". Escolheu
a opção 1 para a sexta linha (23:09) e aprovou o desenho da conversa às 23:38 ("Pode testar"). A arte não vai para o
repositório. Fecha o B8 (menus do início com arte nova, em 16:9).

## Intenção

Última tela do início com a cara nova. Como o Som, ela tem partes que mudam (marcações e Brilho); diferente das outras,
a arte traz uma linha que o jogo não tem: "2560 x 1440", a resolução do monitor em que o mod põe o jogo ao abrir.

## Objetivos

- A tela inteira em 16:9 na resolução do monitor, com o desenho da arte.
- Cada caixinha mostra o que o jogo marca de verdade (`item+0xA8`); nome branco (desmarcada), amarelo-claro (marcada,
  sem halo) ou cinza (o jogo esconde a opção: `+0xAC` = 0).
- Sexta linha da Resolução: a resolução do monitor de quem joga (`g_nat_w` x `g_nat_h`, a mesma do `native_res`),
  marcada quando o jogo está nela. Clicar nela (mouse ou controle) desmarca a resolução do jogo que estiver marcada e
  grava a do monitor no jogo (`0x639f90`/`0x639f92`, como o `native_res` faz ao abrir); vale ao entrar na fase.
- 320 x 240 e 512 x 384 (escondidas pelo jogo, sem modo no monitor) apagadas, sem clique; idem qualquer outra que o
  jogo esconda (o 1024 com "Sem Placa 3D").
- Brilho como a barra do Som: cheia até o valor do jogo (`float` em `+0xF0`), puxador na ponta, "–" e "+" acendem; a
  barra só mostra.
- Controle: anda pelas caixinhas visíveis, pela sexta linha, por "–", "+" e Voltar.
- Título e nomes das colunas nítidos em Lilita One, nas cores da arte.

## Fora do escopo

- Mudar o que as opções fazem, os modos de vídeo oferecidos ou o Brilho em si.
- Tornar 320 x 240 e 512 x 384 escolhíveis.

## Anti-objetivos

- Marca diferente do que o jogo usa; a sexta linha marcada sem o jogo estar na resolução do monitor.
- Halo em volta dos nomes; marcas no fundo onde estavam caixinhas, nomes, títulos ou a barra da arte.

## A tela no jogo (log de 28/11, 22:22:45, e o executável)

Menu 3, quatro painéis:

| Painel | Itens |
|---|---|
| 0 | `xxx` (TV, tipo 4, invisível), rótulos tipo 3 `Resolução`, `Renderização`, `Nível de Detalhes`; `-` (tipo 0, 161,389 12x38), `Brilho` (tipo 2, 182,397 274x10), `+` (469,389); `Voltar` (tipo 4, 35,375 77x64) |
| 1 | tipo 1: `320 X 240`, `512 X 384` (+0xAC = 0), `640 X 480`, `800 X 600`, `1024 X 768` (220,140+40k 125x26) |
| 2 | tipo 1: `Com Placa 3D`, `Sem Placa 3D` (419,140 / 419,180) |
| 3 | tipo 1: `Baixo`, `Médio`, `Alto` (419,260 / 300 / 340) |

- 0x4190b0 marca a resolução pela largura do `config.pc` (320, 512, 640, 800, 1024); com 2560 nenhuma fica marcada.
- Clique numa caixinha (0x41aa10): desmarca a do grupo (`[item+0xA4]+0xC`), inverte `+0xA8` e, se uma resolução ficar
  marcada, grava a dela em `0x639f90`; sem nenhuma marcada, a resolução fica como estava.
- Visível: `+0xAC` = `+0x24` & 0x200 (OpenGL) ou & 0x100 (renderizador 1); 320 e 512 têm `+0x24` = 0.

## Abordagens

| | Escolhida | Descartadas |
|---|---|---|
| Mod | Módulo novo `vid16.c/.h` (contas puras com testes), desenho no DIB pelo `bbfix.c`, como Som e Controles | Encaixar no `m16`: sem caixinha nem barra |
| Nomes das resoluções | Glifos (0–9, x) em Lilita One gerados pelo script, em camadas (inteiro e só o preenchimento), compostos pelo mod para as seis linhas | Texto GDI na hora: sem o degradê e a sombra dos outros nomes |
| Sexta linha | O mod grava a resolução no jogo e desmarca a outra | Só mostrar (o Night escolheu a opção 1) |

## Como funciona

**Script `tools/hd_menu/video16x9.py`:** amplia 2x (Real-ESRGAN); tira título, rótulos das colunas, Brilho, caixinhas,
nomes, barra com puxador e o nome do Voltar; refaz o painel pelos próprios anéis; desenha no fundo o título, os rótulos e
a barra vazia; grava caixinha vazia e marcada (recortadas da arte), nomes das opções em três cores, glifos, faixa cheia,
puxador, "–"/"+" acesos, brilho da linha, Voltar e `layout.ini` em `bin\hd\video16x9`.

**Mod:** reconhece a tela pelos itens (os 10 tipo 1 pelos nomes, a barra `Brilho` com "–"/"+", o Voltar; nenhum outro
clicável visível); desenha fundo, caixinhas e nomes pelo estado, sexta linha, Brilho e realce; traduz o mouse (linha
da arte -> centro do item do jogo; sexta linha e linhas apagadas -> canto vazio); o clique na sexta linha é do mod; o
controle ganha a sexta linha como item a mais. `[video] menu_hd=0` ou sem a pasta: tela de hoje.

## Restrições

- Nada do jogo nem da arte no repositório; o jogo por dentro só muda pela sexta linha (resolução, como o `native_res`).
- Testes no PC do Night com o jogo fechado por ele.

## Decisões do Claude (o Night pode trocar)

- Realce: brilho suave atrás da linha sob o mouse ou o controle e caixinha 6% maior, como o Voltar.
- "x" minúsculo nas resoluções, como na arte.
- "Com/Sem Placa 3D" como no jogo (com `force_opengl=1` o mod volta para o OpenGL ao abrir).
- Sem a sexta linha quando o `native_res` está desligado ou a resolução do monitor é uma das cinco do jogo.
- A mão do Voltar fica dentro do painel na arte: o recorte dela ignora a moldura dourada.
