# B4: ferramenta de remaster das texturas e a receita

Pedido do Night em 27/11 ("Fecha, qual o próximo passo?" ao fechar o B3; "Sim" para escrever este desenho). Em 27/11,
12:31, ele decidiu o alcance: "Vamos seguir só para o meu pc, e depois com o extrator". O extrator virou o B9 no quadro.

## Intenção

As texturas do cenário são do ano 2001: pequenas (64x64 na maioria) e borradas na tela de hoje. O B2 e o B3 acharam um
jeito de refazê-las em 4x sem mudar o desenho do jogo:
- o FLUX.2 klein 4B, rodando na placa do Night;
- um pedido rígido sobre o formato e uma descrição exata do que há em cada textura;
- correção de cor quando o klein mexe nas cores;
- o Fiel (Real-ESRGAN anime 6B) como reserva.

O B4 transforma esse teste de 8 texturas numa ferramenta para todas. Ela:
- **gera** as versões novas;
- **mostra** cada uma ao lado da original, para o Night escolher depressa;
- **guarda** as escolhas numa receita de texto, que pode ir para o GitHub.

O olho do Night decide cada textura (o B5 é ele passando por todas). A ferramenta existe para que essa passada seja
rápida e para que nada do que ele escolheu se perca.

## Objetivos

- Ler o `texdump.bin` do B1 e separar as texturas que valem refazer.
- Para cada uma, ter quatro candidatas lado a lado:
  1. a original;
  2. a Fiel;
  3. a klein;
  4. a klein com correção de cor.
- Uma página no PC do Night para escolher com o teclado, refazer a klein com outra semente ou com a descrição editada, e
  ver as texturas que se repetem lado a lado (para achar emendas).
- A escolhida sai em 4x em `bin\hd\cena\<assinatura>.bmp`, pronta para o carregador do B6.
- A receita guarda, de cada textura: descrição, semente, ajustes e escolha. Basta ela, mais as originais, para gerar tudo
  de novo.
- A ferramenta pode rodar de novo quando o B1 juntar texturas novas: só as novas entram, nada do que foi escolhido muda.

## Fora do escopo

- **Mostrar as texturas novas no jogo:** isso é o B6, o carregador no mod. No B4, o Night julga pela página.
- **Tirar as originais dos arquivos do jogo para outros jogadores:** é o B9, o extrator. No B4, a única fonte é o
  `texdump.bin` do PC do Night.
- **Letras, HUD e arte dos menus:** já têm os pacotes deles em `bin\hd\letras`, `bin\hd\hud` e `bin\hd\menu`.
- **Os modelos dos personagens:** são o projeto C.

## Anti-objetivos

- Textura com o desenho mudado: coisas a mais ou a menos, peças fora do lugar, cor diferente sem o Night pedir.
- Emenda aparecendo onde a textura se repete no chão ou na parede.
- Recorte (alfa) diferente do da original: folha com buraco onde não tinha, borda com halo.
- Imagem do jogo indo para o GitHub ou para qualquer serviço fora do PC do Night.

## Restrições

- **Nenhuma imagem do jogo no repositório.** Vão para o GitHub só o código e a receita, que é texto. As originais, as
  candidatas e as escolhidas ficam no PC do Night.
- **Nenhuma textura vai para serviço de fora.** A geração roda na placa dele (RTX 3080 Ti, 12 GB); nada de API na
  nuvem. Como no B2 e no B3, as folhas vêm para esta sessão comigo, para eu descrever, e não saem daqui.
- **Ambiente da placa:** o que já existe em `C:\BBLIT2\b2b`:
  - a venv, com torch 2.11 cu128, diffusers 0.43 e transformers 5.24;
  - o cache do Hugging Face, só com o FLUX.2 klein 4B.

  O klein usa cerca de 9 GB de pico, com `enable_model_cpu_offload`.
- **Steam e jogo fechados enquanto gera.** Com o Steam aberto, a placa ficou sem memória e cada textura levou de 6 a 7
  minutos em vez de 14 s. O jogo também disputa a placa, e o B1 continua: geração e página só com o jogo fechado.
- **O `texdump.bin` é do B1:** a ferramenta só lê, nunca escreve nele.
- **Assinatura:** é o mesmo número de 64 bits que o mod usa para o HUD e as letras, gravado no cabeçalho do texdump
  (`%016llx` de `alto << 32 | baixo`). Ela só não muda com o menu Vídeo porque, com `color_adjust_scene=1` (o padrão da
  0.15), as paletas ficam com as cores originais. Com 0, ela mudaria com o Brilho. Isso pesa no B6 e no B9; no B4 o dump é
  um só.

## Abordagens

O jeito de gerar foi decidido no B2 e no B3. Os resultados de cada um:

| Jeito | Resultado |
|---|---|
| Fiel (ESRGAN anime 6B) | Fiel ao desenho, mas mole: não inventa detalhe. Fica de reserva. |
| ESRGAN x4plus | Mais duro, com ruído; descartado. |
| SD 1.5 + Tile | Muda o desenho; descartado. |
| Qwen-Image-2.1 | Bom, mas pesado (4 bits, 40 passos) e mudava as cores; descartado e apagado do SSD. |
| **FLUX.2 klein 4B** a partir da Fiel, com pedido rígido e descrição exata | **Escolhido.** Fiel e com detalhe. A cor às vezes escorrega; a correção de cor fica opcional. |

Para a ferramenta havia três formas:

- **Tudo em lote e folhas de imagens, como no B2.**
  - A favor: o mais simples.
  - Contra: para refazer uma textura, o Night teria de me dizer qual e esperar outra rodada. Com centenas de texturas, a
    curadoria se arrastaria.
- **Lote para a primeira rodada e uma página local com servidor no PC do Night (a escolhida).**
  - A favor: a escolha grava na hora; refazer com outra semente ou outra descrição leva uns 14 s, na mesma tela.
- **Uma página publicada (artifact) ou geração na nuvem.**
  - Descartada: as texturas não podem sair do PC dele e a geração precisa da placa dele.

## Como funciona

### 1. Extrair (`extrair`)

- Lê o `texdump.bin` (cabeçalho TEX1 de 8 DWORDs e depois os pixels RGBA). Cada assinatura entra uma vez: o dump repete
  as texturas a cada sessão.
- Grava em `trabalho\<assinatura>\orig.png`, na mesma orientação das letras (`read_bmp32` / `write_bmp32` de `hud.py`).
- **Pula as texturas que já têm dono:** assinaturas presentes em `bin\hd\letras`, `bin\hd\letras\fonte`, `bin\hd\hud`,
  `bin\hd\hud\fonte` e `bin\hd\hud\medalhao`, mais os ícones dos botões que o mod já troca.
- **Classifica cada textura sozinha.** O Night pode mudar qualquer classificação na página.
  - **pular:** lado menor que 8 px, ou cor lisa (quase sem variação).
  - **pequena:** lado menor que 32 px. Por padrão, só Fiel; a klein fica opcional.
  - **cinza:** o jogo pinta por cima; a versão nova sai em cinza.
  - **alfa:** tem pixels transparentes. A cor dos transparentes vem dos vizinhos (`dilate` do B2); o alfa final vem da
    Fiel.
  - **repete:** as bordas continuam do outro lado (`tileable` do B2). Ganha o conserto da emenda.
  - **texto:** marcada por mim ao descrever (placas, letreiros). A escolha padrão é a Fiel, porque o klein pode trocar
    letras.
  - **personagem:** marcada por mim ao descrever (Pernalonga, Taz, Vovó, inimigos, itens). São mapas recortados em
    pedaços que a malha costura; o klein poderia mexer um pedaço de lugar. A escolha padrão é a Fiel, e a klein fica
    opcional.
- **Grupos**, que recebem a mesma descrição, semente e escolha, e que a página mostra juntos:
  - **animada:** quadros de uma mesma animação (água, fogo). Eu marco ao descrever. A página mostra os quadros em
    sequência; a escolha padrão é a Fiel, porque o klein inventaria um detalhe diferente em cada quadro e a animação
    tremeria.
  - **vizinhas:** texturas diferentes cujas bordas continuam uma na outra (mesma medida da emenda, entre texturas
    diferentes). A extração lista os pares candidatos e a página mostra a vizinha encostada. Quando o Night confirma o
    par, a escolha padrão dele vira a Fiel. Gerar o par montado numa imagem só não entra no B4. Só vale a pena se o B6
    mostrar emendas de verdade no jogo.

  Na extração de 27/11:
  - nenhuma animação;
  - 62 pares candidatos a vizinhas entre 230 texturas opacas com desenho. Os que vi eram peças do mesmo estilo
    (molduras de pedra, caixotes), não uma imagem cortada.

  As fases que o B1 ainda não passou podem trazer os dois.

Hoje o dump tem 644 assinaturas, e 451 delas com 32x32 ou mais. Os números crescem com o B1.

### 2. Descrever (`folhas`)

- A ferramenta monta folhas numeradas, com 40 texturas por folha, ampliadas, e as que se repetem em 2x2.
- **Eu escrevo as descrições olhando as folhas:** em inglês, no estilo do B3, exatas sobre o que há e onde. Elas vão para
  a receita. Cores eu só cito quando a descrição precisa delas.
- O Night revê as descrições na página, ao lado da imagem, e corrige quando quiser.

### 3. Gerar (`gerar`)

O código do B2 e do B3 é a referência. Hoje ele está fora do repositório: em `/home/claude/b2` e, no PC do Night, em
`C:\BBLIT2\b2b`. No B4 ele entra em `tools\hd_cena`, só o código.
- `b2c.py`: o pedido rígido (`STRICT`, com `{what}` e `{pal}`). A klein recebe a Fiel como imagem de referência
  (`image=`), sem força de img2img.
- `b2b.py`: carregar o klein e chamar com a semente.
- `b2_esrgan.py`: `dilate`, `tileable`, a Fiel com margem.
- `b2c_sheet.py`: `corrige`, a correção de cor.

Em lote, só as que ainda não têm candidatas. O mesmo comando refaz uma lista de assinaturas.

- **Fiel:** ESRGAN anime 6B em 4x.
  - Margem de 8 px antes de ampliar: dá a volta nas que se repetem, espelha nas outras.
  - O alfa é ampliado à parte.
- **klein:**
  - Entra a Fiel ampliada até o lado maior ter 1024 px, sem mudar a proporção (lados múltiplos de 16).
  - Pedido rígido do B3 com a descrição. As cores em hex só entram quando a receita pede.
  - 4 passos, `guidance_scale` 1,0.
  - Semente da receita; na primeira vez, tirada da própria assinatura.
- **Acabamento, igual para as candidatas:**
  - reduzir até 4x da original;
  - cinza quando a original é cinza;
  - alfa da Fiel;
  - a variante **klein + cor**, com a correção do B3 (`corrige`: luz e contraste da original, cor da original borrada
    mais metade do detalhe fino do klein).
- **Emenda das que se repetem:**
  - gerar a klein duas vezes: da Fiel e da Fiel deslocada meia textura;
  - juntar as duas com uma máscara que usa a primeira no meio e a segunda perto das bordas.
  - A emenda é medida (a razão do B2: diferença na borda contra a diferença no meio).

  Se continuar acima da Fiel, a página avisa.
- **Saída:** em `trabalho\<assinatura>\`, com `fiel.png`, `klein_<semente>.png` e `klein_<semente>_cor.png`. Nada
  apagado: uma semente refeita é outro arquivo.

### 4. Escolher (`pagina`)

Um servidor Python só no `127.0.0.1` do PC do Night. Ele abre no navegador dele.

- **Por textura, as quatro candidatas lado a lado**, grandes. A original aparece ampliada sem suavizar.
  - Fundo xadrez para as que têm alfa.
  - Tecla para ver as que se repetem em 3x3.
- **Teclas:**
  - `1` a `4`: escolhe e passa para a próxima;
  - `←`/`→`: anda;
  - `R`: nova semente;
  - `E`: editar a descrição e refazer;
  - `H`: liga ou desliga as cores em hex no pedido;
  - `P`: pular a textura (fica a original);
  - `Z`: desfazer a última escolha.
- **Filtros:** pendentes, escolhidas, por tipo, avisos de emenda. Um contador mostra quantas faltam.
- **Refazer roda no próprio servidor:** o klein é carregado na primeira vez e fica na placa enquanto a página estiver
  aberta.
- **Cada escolha grava na hora:**
  - a receita;
  - o `bin\hd\cena\<assinatura>.bmp` em 4x, no formato das letras (BMP de 32 bits).

  Escolher a original ou pular apaga esse arquivo, se existir.

### 5. Receita

A receita fica em `tools\hd_cena\receita.json` no repositório. Durante a curadoria, a cópia viva fica no PC do Night, e
eu trago para o repositório em cada sessão.

```json
{
  "versao": 1,
  "modelo": {"klein": "black-forest-labs/FLUX.2-klein-4B@<revisão>", "fiel": "RealESRGAN_x4plus_anime_6B"},
  "pedido": "<pedido rígido do B3, com {what} e {pal}>",
  "texturas": {
    "2fe67270ecd1a29f": {
      "tam": [128, 128], "tipo": ["repete", "cinza"],
      "descricao": "light grey rounded stone slabs, a seamless ground texture",
      "cores": false, "semente": 1001, "escolha": "klein_cor", "grupo": null, "nota": ""
    }
  }
}
```

- A `escolha` é uma de: `original`, `fiel`, `klein`, `klein_cor`, ou ainda vazia.
- O `grupo` liga as texturas de uma animação ou de um par de vizinhas: `{"tipo": "animada", "id": "agua1"}`.
- O comando `aplicar` refaz `bin\hd\cena` só com a receita e as originais.
  - No PC do Night, com a mesma placa e as mesmas versões, sai igual.
  - Em outra placa, a klein pode variar no detalhe. A Fiel e a correção de cor saem iguais.

## Onde fica

- **Código:**
  - em `tools\hd_cena\`, ao lado de `tools\hd_menu`, cujo `hud.py` ele reaproveita (BMP) e o ESRGAN de `make_pack.py`;
  - testes em `tools\hd_cena\test_*.py`, só com imagens sintéticas.
- **No PC do Night:**
  - o código em `C:\BBLIT2\remaster\`, rodando com a venv do `C:\BBLIT2\b2b`;
  - as candidatas em `C:\BBLIT2\remaster\trabalho\`;
  - as escolhidas em `C:\BBLIT2\bin\hd\cena\`.
- **Atalhos `.bat` para o Night:** um para gerar, que deixa o PC acordado até acabar (`acordado.ps1`), e um para abrir a
  página.

## Testes

Todos sem imagens do jogo:
- leitura de um `texdump.bin` sintético com repetidas;
- classificação: pular, pequena, cinza, alfa, repete;
- assinaturas que já têm dono ficam fora;
- acabamento: alfa da Fiel, cinza, tamanho 4x;
- a correção de cor leva a média e o contraste da original;
- a junção da emenda numa textura sintética que se repete: emenda menor que a de uma só passada;
- ida e volta da receita;
- BMP de saída na mesma orientação das letras;
- servidor com um gerador falso: escolher grava a receita e o BMP; pular apaga.

O klein e o ESRGAN de verdade não rodam nos testes. Eles ficam atrás de uma interface `gerar(ref, pedido, semente)`.

## Números

- **klein:** cerca de 14 s por textura. As 451 de 32x32 ou mais levam perto de 1 h 45; as que se repetem levam o dobro
  pela segunda passada.
- **Fiel:** na CPU, poucos segundos cada.
- Rodando numa noite, com o PC acordado, a primeira rodada termina inteira.

## Deixado para quem construir

- Os limites exatos da cor lisa e da largura da máscara da emenda: escolher nas 8 texturas do B2 e anotar.
- O formato interno do servidor (rotas, JSON). A página é um HTML só, sem dependências de fora.
- Como as folhas são numeradas e como eu devolvo as descrições: um JSON por folha, juntado na receita.

## Decisões minhas, para o Night conferir

1. **As cores em hex ficam desligadas por padrão.** Entram por textura, quando a klein escorregar na cor (tecla `H`).
2. **Texturas com menos de 32 px de lado ficam só com a Fiel por padrão.** Nesse tamanho o klein inventa mais do que
   melhora.
3. **Placas e letreiros saem com a Fiel por padrão.** O klein pode trocar letras.
4. **A emenda é consertada com duas passadas do klein** (normal e deslocada meia textura). Quando não der certo, a
   página avisa e a Fiel fica disponível.
5. **Escolher grava o BMP na hora.** Quando o B6 existir, basta abrir o jogo para ver.
6. **Texturas de personagens e itens entram, com a Fiel por padrão.** O Pernalonga e o Taz também, porque o projeto C
   vem depois e só troca os dois no seu PC.
7. **Animações e vizinhas viram grupos, com a Fiel por padrão.** Montar as vizinhas numa imagem só fica para depois do
   B6, se aparecer emenda no jogo.
8. **Eu vejo as texturas nesta sessão para descrever**, como no B2 e no B3. Elas não vão para nenhum outro serviço nem
   para o GitHub.
