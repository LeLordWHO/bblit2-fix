# B4: ferramenta de remaster das texturas e receita — plano de construção

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: use superpowers:subagent-driven-development ou superpowers:executing-plans
> para executar este plano tarefa por tarefa. Os passos usam caixinhas (`- [ ]`) para acompanhar.

**Objetivo:** construir a ferramenta do B4 em `tools/hd_cena/`. Ela:
- lê o `texdump.bin`;
- gera as candidatas (Fiel, klein, klein + cor);
- mostra as quatro numa página local para o Night escolher;
- guarda as escolhas na receita e a escolhida em `bin\hd\cena\<assinatura>.bmp`.

**Arquitetura:** os módulos pequenos e puros fazem a leitura, a classificação, o acabamento e a receita, e são testados
com imagens sintéticas. Os modelos de verdade (ESRGAN e klein) ficam atrás da interface `Gerador`. Os testes usam um
gerador falso, e o real só roda no PC do Night. A página é um servidor `http.server` em `127.0.0.1` com um HTML só.

**Ferramentas:**
- Python 3 com numpy, Pillow, scipy, scikit-image, onnxruntime (ESRGAN na CPU) e pytest;
- no PC, a venv de `C:\BBLIT2\b2b`, com torch 2.11 cu128, diffusers 0.43 (`Flux2KleinPipeline`) e transformers 5.24.

**Desenho:** `docs/superpowers/specs/2026-11-27-texturas-remaster-design.md`

## Regras globais

- **Nenhuma imagem do jogo no repositório.** Testes só com imagens sintéticas. A receita é texto.
- **O `texdump.bin` só é lido**, nunca escrito.
- **Nenhuma textura vai para serviço de fora.** A página escuta só em `127.0.0.1`.
- **Assinatura:**
  - texto de 16 dígitos hexadecimais minúsculos: `'%016x' % (alto << 32 | baixo)`, do cabeçalho TEX1 de 8 DWORDs
    (`0x31584554, w, h, formato, tipo, interno, baixo, alto`);
  - semente inicial: `int(assinatura[-8:], 16) & 0x7fffffff`.
- **Orientação:** a linha 0 do dump é a de baixo (a do OpenGL). A imagem "de pé" é `dump[::-1]`, a mesma orientação do
  `read_bmp32`. A saída é gravada com `hud.write_bmp32`, como as letras.
- **Saída:** `bin\hd\cena\<assinatura>.bmp`, RGBA 32 bits, exatamente 4x a original.
- **Pedido do klein:** o `STRICT` de `/mnt/user-data/outputs/b2b/b2c.py`, copiado sem mudar uma palavra. A parte
  `{pal}` é `'; use exactly these main colors: ' + ', '.join(hex)` quando `cores` é verdadeiro; senão, vazia.
- **Chamada do klein:**
  - `Flux2KleinPipeline.from_pretrained('black-forest-labs/FLUX.2-klein-4B', torch_dtype=torch.bfloat16)`;
  - `enable_model_cpu_offload()`;
  - `pipe(image=ref, prompt=..., height=H, width=W, guidance_scale=1.0, num_inference_steps=4,
    generator=torch.Generator('cuda').manual_seed(semente))`.
- **Tamanho de geração do klein:** o lado maior com 1024 e o outro proporcional, arredondado a múltiplo de 16. Para
  32x64, sai 512x1024.
- **Receita, versão 1**, com os campos do desenho:
  - por textura: `tam`, `tipo`, `descricao`, `cores`, `semente`, `escolha`, `grupo`, `nota`;
  - `escolha`: `original`, `fiel`, `klein`, `klein_cor`, ou `None` (ainda vazia).
- **Comando dos testes:** `cd tools/hd_cena && python3 -m pytest -q` (e a suíte de `tools/hd_menu` continua verde).

## Onde o uso pode quebrar (foco da revisão)

1. **`texdump.bin` cortado no fim:** o jogo estava gravando, ou caiu no meio de uma textura. A leitura para na última
   entrada inteira e avisa; não quebra. (Teste na tarefa 1.)
2. **Mesma assinatura com pixels diferentes:** fica a primeira e a extração avisa. (Tarefa 1.)
3. **Rodar `extrair` e `gerar` de novo depois de escolhas:** descrição, semente, escolha e grupo já gravados não mudam.
   As candidatas já feitas não são refeitas. (Tarefa 3.)
4. **Escolher na página uma candidata que não existe** (a geração falhou): a página responde com erro e não grava BMP.
   (Tarefa 5.)
5. **Textura que não é quadrada** (32x64, 128x64): o klein gera na proporção, e o acabamento devolve exatamente 4x.
   (Tarefas 2 e 3.)

---

### Task 1: dump e receita

**Arquivos:**
- Criar: `tools/hd_cena/dump.py`, `tools/hd_cena/receita.py`, `tools/hd_cena/test_dump.py`,
  `tools/hd_cena/test_receita.py`

**Interfaces:**
- Produz:
  - `ler_dump(path) -> tuple[dict[str, np.ndarray], list[str]]`: assinatura -> RGBA uint8 de pé, mais a lista de avisos
    (cortado no fim, assinatura repetida com pixels diferentes).
  - `semente_de(assinatura: str) -> int`.
  - `carregar(path) -> dict` (receita vazia `{'versao': 1, 'modelo': {...}, 'pedido': STRICT, 'texturas': {}}` quando
    não existe).
  - `salvar(receita: dict, path) -> None`: grava num `.tmp` e troca com `os.replace`.
  - `entrada(assinatura, tam, tipos) -> dict`: valores iniciais (`descricao` `''`, `cores` False, semente de
    `semente_de`, `escolha` None, `grupo` None, `nota` `''`).
  - `juntar(receita, novas: dict[str, dict]) -> int`: acrescenta só as assinaturas que faltam e devolve quantas.
  - `STRICT: str`.

- [ ] **Passo 1: testes que falham**
  - `test_le_dump_sintetico`: um arquivo com 3 entradas TEX1 (2x2, 4x2, 2x2 repetida). Devolve 2 assinaturas.
    `out[h][0]` é a linha 1 do dump (de pé).
  - `test_dump_cortado_no_fim`: o mesmo arquivo sem os últimos 5 bytes. Devolve as entradas inteiras e um aviso com
    "cortado".
  - `test_mesma_assinatura_pixels_diferentes`: a mesma assinatura duas vezes com pixels diferentes. Fica a primeira e
    vem um aviso com a assinatura.
  - `test_semente_de`: `semente_de('2fe67270ecd1a29f') == 0x0ecd1a29f & 0x7fffffff`.
  - `test_receita_ida_e_volta`: `salvar` e `carregar` devolvem a mesma receita. Não sobra `.tmp`.
  - `test_juntar_nao_mexe_no_que_existe`: uma entrada com descrição, semente 7 e escolha `'fiel'`. `juntar` com a mesma
    assinatura e mais uma nova devolve 1, e a antiga fica idêntica.
  - `test_strict_igual_ao_b3`: `STRICT` começa com `'Redraw this low-resolution game texture'` e contém `'{pal}'` e
    `'{what}'`.
- [ ] **Passo 2:** `python3 -m pytest -q test_dump.py test_receita.py`. Esperado: falha (módulos não existem).
- [ ] **Passo 3:** implementar `dump.py` e `receita.py`. A leitura usa `struct.unpack_from('<8I')` e para quando faltam
  bytes para o cabeçalho ou para os pixels.
- [ ] **Passo 4:** rodar de novo. Esperado: 7 passam.
- [ ] **Passo 5:** commit "B4: leitura do texdump e receita".

### Task 2: classificação e acabamento

**Arquivos:**
- Criar: `tools/hd_cena/classifica.py`, `tools/hd_cena/acabamento.py`, `tools/hd_cena/test_classifica.py`,
  `tools/hd_cena/test_acabamento.py`

**Interfaces:**
- Consome: `hud.read_bmp32` (para `donos`).
- Produz (`classifica.py`):
  - `tipos(rgba) -> list[str]`, com tipos de `{'pular', 'pequena', 'cinza', 'alfa', 'repete'}`. As regras:
    - `pular`: `min(w, h) < 8` ou cor lisa (desvio do RGB opaco `< LISA`, constante `LISA = 2.0`, ajustada na tarefa
      6);
    - `pequena`: `min(w, h) < 32`;
    - `cinza`: `np.ptp(rgb, axis=2).max() < 8`;
    - `alfa`: algum alfa `< 255`;
    - `repete`: `tileable(rgb)` do B2 e não `alfa`.
  - `tileable(rgb) -> bool` e `dilate(rgba) -> rgb`, copiados do `b2_esrgan.py`.
  - `donos(bin_dir) -> set[str]`: nomes `<16 hex>.bmp` em `hd\letras`, `hd\letras\fonte`, `hd\hud`, `hd\hud\fonte`,
    `hd\hud\medalhao`, mais os `m_<hex>.bmp` do medalhão.
  - `vizinhas(texs: dict[str, np.ndarray]) -> list[tuple[str, str, str, float]]`: pares `(a, b, 'direita'|'baixo',
    medida)`.
    - Mesmo lado em comum, só texturas opacas com desenho.
    - A diferença na junção fica abaixo de `0,9 ×` a diferença entre vizinhos no meio, mais 1.
    - E fica abaixo de metade da diferença da própria textura com ela mesma (quem continua em si mesma não entra).
- Produz (`acabamento.py`):
  - `corrige(k: Image, ref: Image, sigma=10) -> Image`: copiada do `b2c_sheet.py`.
  - `tamanho_klein(w, h) -> tuple[int, int]`.
  - `acabar(img: Image, orig: np.ndarray, fiel: np.ndarray, tps: list[str]) -> np.ndarray`:
    - reduz com LANCZOS até `(4w, 4h)`;
    - cinza quando `'cinza'`;
    - alfa da Fiel quando `'alfa'`.
  - `emenda(rgb) -> float`: a razão do B2 (diferença média através da borda / diferença média entre vizinhos no meio).
  - `juntar_emenda(a: np.ndarray, b_rolada: np.ndarray, largura=0.25) -> np.ndarray`:
    - `b_rolada` é a klein gerada da Fiel deslocada meia textura, já desfeito o deslocamento;
    - peso de `b` = 1 perto das bordas e 0 no meio, numa rampa suave de `largura` da textura.
- [ ] **Passo 1: testes que falham**
  - `test_tipos`:
    - 4x4 vira `pular`;
    - cinza aleatório 64x64 vira `cinza`;
    - com um pixel de alfa 0 vira `alfa`;
    - um padrão xadrez 32x32 periódico vira `repete`;
    - 16x64 vira `pequena`.
  - `test_donos` em pasta temporária: `hd\letras\0123456789abcdef.bmp` e `hd\hud\medalhao\m_fedcba9876543210.bmp`
    entram; `hd\letras\LilitaOne-Regular.ttf` não.
  - `test_vizinhas_acha_imagem_cortada`: um gradiente 64x32 cortado em duas 32x32 vira o par `(a, b, 'direita', ...)`.
    Duas texturas de ruído independente não formam par.
  - `test_corrige_leva_media_e_contraste`: o L* médio e o desvio do resultado ficam a ±1 dos da referência.
  - `test_tamanho_klein`: `(64, 64) -> (1024, 1024)`, `(32, 64) -> (512, 1024)`, `(128, 64) -> (1024, 512)`,
    `(48, 64) -> (768, 1024)`.
  - `test_acabar`:
    - 32x64 com imagem 512x1024 sai `(256, 128, 4)`;
    - com `'cinza'`, os três canais saem iguais;
    - com `'alfa'`, o alfa é o da Fiel.
  - `test_juntar_emenda_diminui_emenda`:
    - textura que se repete, com um degrau forte só na borda da passada `a`;
    - a passada `b_rolada` tem o degrau só no meio;
    - `emenda(juntar_emenda(a, b))` sai menor que `emenda(a)` e menor que 1,3.
- [ ] **Passo 2:** `python3 -m pytest -q test_classifica.py test_acabamento.py`. Esperado: falha.
- [ ] **Passo 3:** implementar.
- [ ] **Passo 4:** rodar de novo. Esperado: todos passam.
- [ ] **Passo 5:** commit "B4: classificação, acabamento e emenda".

### Task 3: gerador e comandos `extrair`, `gerar`, `aplicar`

**Arquivos:**
- Criar: `tools/hd_cena/gerador.py`, `tools/hd_cena/cena.py`, `tools/hd_cena/test_cena.py`

**Interfaces:**
- Consome: tudo das tarefas 1 e 2.
- Produz (`gerador.py`):
  - `class Gerador` com `fiel(rgb: np.ndarray, wrap: bool) -> np.ndarray` (4x, uint8) e
    `klein(ref: Image, pedido: str, semente: int, tam: tuple[int, int]) -> Image`.
  - `GeradorReal(cache_onnx, hf_home)`:
    - `fiel` com `make_pack.get_session` e a margem de 8 px do `b2_esrgan.run` (wrap ou reflect);
    - `klein` como nas regras globais, com o modelo carregado na primeira chamada.
  - `GeradorFalso`:
    - `fiel` = repetição 4x;
    - `klein` = a ref redimensionada com um ruído da semente;
    - conta as chamadas.
- Produz (`cena.py`):
  - `extrair(dump, bin_dir, trab, rec) -> dict`: grava `trab/<h>/orig.png`, junta as entradas novas e grava
    `trab/vizinhas.json`. Devolve `{'novas', 'donos', 'avisos'}`.
  - `pedido(rec, h) -> str`: o `STRICT` com a descrição e, quando `cores` é verdadeiro, as 5 cores mais comuns da
    original em `#rrggbb`.
  - `gerar(trab, rec, ger, so=None) -> dict`:
    - por textura:
      - pula as de tipo `pular`;
      - Fiel quando falta `fiel.png`;
      - klein quando falta `klein_<semente>.png` e a textura não é `pequena` nem de `grupo` `animada` (salvo em `so`,
        a lista para refazer);
      - para `repete`, duas passadas com `juntar_emenda`;
      - grava `klein_<semente>_cor.png` com `corrige`;
      - anota `emenda` da klein e da Fiel em `trab/<h>/medidas.json`;
    - devolve contadores.
  - `escolhida(trab, rec, h) -> np.ndarray | None`: a imagem 4x da escolha (`None` para `original` ou vazia).
  - `gravar_escolha(bin_dir, trab, rec, h) -> None`: escreve ou apaga `bin\hd\cena\<h>.bmp`.
  - `aplicar(trab, rec, ger, bin_dir) -> int`: refaz o que faltar das escolhidas e grava todas.
  - `main(argv)`:
    - subcomandos `extrair`, `folhas`, `gerar`, `pagina`, `aplicar`;
    - opções `--dump`, `--bin`, `--trab`, `--receita`, `--so h1,h2`.
- [ ] **Passo 1: testes que falham** (todos com o `GeradorFalso` e um dump sintético de 4 texturas: uma comum 64x64,
  uma 32x64, uma 16x16 e uma 4x4)
  - `test_extrair_grava_originais_e_receita`: 3 entradas na receita. A 4x4 entra com tipo `pular`, e o `orig.png` está
    de pé.
  - `test_extrair_ignora_donos`: com a assinatura da 64x64 em `bin/hd/letras`, ela fica fora.
  - `test_gerar_cria_candidatas`:
    - a 64x64 tem `fiel.png`, `klein_<s>.png` e `klein_<s>_cor.png`, em 256x256;
    - a 32x64 tem a klein pedida em `(512, 1024)` e o acabamento em `(256, 128)`;
    - a 16x16 só tem Fiel.
  - `test_rodar_de_novo_nao_refaz_nem_apaga`:
    - depois de mudar a descrição e a escolha de uma, `extrair` e `gerar` de novo;
    - o gerador falso conta 0 chamadas novas;
    - a receita mantém a descrição e a escolha.
  - `test_refazer_com_so`: `gerar(..., so=[h])` com a semente trocada cria `klein_<nova>.png` e mantém a antiga.
  - `test_pedido_com_e_sem_cores`: sem cores, o texto termina na descrição e não tem `#`; com cores, tem 5 `#`.
  - `test_aplicar_grava_bmp_4x`: com a escolha `klein_cor`, `bin/hd/cena/<h>.bmp` é lido por `read_bmp32` em 4x; com
    `original`, o arquivo não existe.
- [ ] **Passo 2:** `python3 -m pytest -q test_cena.py`. Esperado: falha.
- [ ] **Passo 3:** implementar. O `GeradorReal` não tem teste aqui; ele é provado no PC, na tarefa 6.
- [ ] **Passo 4:** rodar de novo. Esperado: passam.
- [ ] **Passo 5:** commit "B4: gerador e comandos extrair, gerar e aplicar".

### Task 4: folhas para as descrições

**Arquivos:**
- Criar: `tools/hd_cena/folhas.py`, `tools/hd_cena/test_folhas.py`

**Interfaces:**
- Produz:
  - `folhas(trab, rec, saida, por_folha=40) -> list[str]`:
    - PNGs `folha_NN.png` com as texturas sem descrição, nem `pular`, nem de dono;
    - cada célula com o número, a original ampliada sem suavizar (as `repete` em 2x2) e o tamanho;
    - mais `folha_NN.json` com `{numero: assinatura}`.
  - `ler_descricoes(rec, folha_json, respostas_json) -> int`:
    - `respostas` é `{numero: {"descricao": str, "tipo_extra": [...], "grupo": {...}?}}`;
    - os `tipo_extra` aceitos são `texto`, `personagem` e `animada`;
    - `texto` e `personagem` põem a escolha padrão `fiel` quando a escolha está vazia.
- [ ] **Passo 1: testes que falham**
  - `test_folhas_numera_e_pula`: 45 texturas, das quais 3 já descritas e 2 do tipo `pular`, dão 2 folhas e 40
    números na primeira.
  - `test_ler_descricoes`:
    - grava a descrição;
    - `personagem` vira tipo, e a escolha vazia vira `fiel`;
    - uma escolha já feita não muda;
    - número desconhecido vira erro.
- [ ] **Passo 2:** rodar. Esperado: falha.
- [ ] **Passo 3:** implementar. A fonte é a padrão do PIL; as folhas não levam a Lilita.
- [ ] **Passo 4:** rodar. Esperado: passam.
- [ ] **Passo 5:** commit "B4: folhas para as descrições".

### Task 5: página de escolha

**Arquivos:**
- Criar: `tools/hd_cena/pagina.py`, `tools/hd_cena/pagina.html`, `tools/hd_cena/test_pagina.py`

**Interfaces:**
- Consome: `gerar`, `gravar_escolha`, `salvar` e `carregar` das tarefas anteriores.
- Produz:
  - `criar_servidor(trab, receita_path, bin_dir, ger, porta=8765) -> ThreadingHTTPServer`, preso a `127.0.0.1`.
  - Rotas, todas em JSON:
    - `GET /api/lista?filtro=pendentes|escolhidas|tipo:<t>|aviso`;
    - `GET /api/textura/<h>`: entrada da receita, candidatas existentes, medidas e vizinhas;
    - `GET /img/<h>/<arquivo>`: só nomes da pasta da textura;
    - `POST /api/escolher {h, escolha}`;
    - `POST /api/refazer {h, semente?, descricao?, cores?}`: sem semente, `semente + 1`;
    - `POST /api/pular {h}`;
    - `POST /api/grupo {h, outro, tipo}`, com `tipo` `vizinhas` ou `animada`:
      - liga as duas texturas num grupo, ou põe a segunda no grupo da primeira;
      - quem está sem escolha recebe `fiel`;
    - `POST /api/desfazer`: volta a última escolha da sessão.
  - Escolher, pular ou refazer uma textura de grupo `animada` vale para todas as do grupo: mesma escolha, mesma semente e
    mesma descrição.
  - Um lock serializa receita e geração. Cada mudança grava a receita na hora.
  - `pagina.html`:
    - a original ampliada (`image-rendering: pixelated`), a Fiel, a klein e a klein + cor;
    - fundo xadrez quando `alfa`;
    - `T` mostra 3x3 das `repete`;
    - os quadros das `animada` aparecem em sequência;
    - teclas `1`–`4`, `←`/`→`, `R`, `E`, `H`, `P`, `Z`;
    - contador de pendentes.
- [ ] **Passo 1: testes que falham** (servidor na porta 0, numa thread, com o `GeradorFalso` e o cenário da tarefa 3)
  - `test_escolher_grava_receita_e_bmp`: `escolher klein` grava a receita em disco e o `bin/hd/cena/<h>.bmp` em 4x.
  - `test_escolher_candidata_que_falta`: `escolher klein` numa textura sem `klein_*.png` dá 409, e nem a receita nem o
    BMP mudam.
  - `test_pular_e_desfazer`:
    - `pular` apaga o BMP e põe `original`;
    - `desfazer` volta a escolha anterior e o BMP.
  - `test_refazer_nova_semente`: a receita passa a ter `semente + 1`, e o arquivo novo aparece na lista de candidatas.
  - `test_grupo_vizinhas`: `grupo` liga A e B; as duas ficam com o mesmo `grupo`, e a B sem escolha passa a `fiel`.
  - `test_animada_escolhe_o_grupo_todo`: com 3 texturas no mesmo grupo `animada`, `escolher fiel` numa grava a escolha
    e os 3 BMPs.
  - `test_img_nao_sai_da_pasta`: `/img/<h>/../receita.json` dá 404.
  - `test_escuta_so_local`: `server.server_address[0] == '127.0.0.1'`.
- [ ] **Passo 2:** rodar. Esperado: falha.
- [ ] **Passo 3:** implementar o servidor e o HTML. O HTML não usa nada da internet.
- [ ] **Passo 4:** rodar. Esperado: passam.
- [ ] **Passo 5:** commit "B4: página de escolha".

### Task 6: no PC do Night, as 8 texturas do B2

**Arquivos:**
- Criar:
  - `tools/hd_cena/pc/gerar.bat`: chama `acordado.ps1` e `cena.py gerar` com a venv;
  - `tools/hd_cena/pc/pagina.bat`: `cena.py pagina` e abre `http://127.0.0.1:8765`;
  - `tools/hd_cena/README.md`.

**Passos (sem jogo nem Steam abertos):**
- [ ] **Passo 1:** na venv do `C:\BBLIT2\b2b`, instalar o que faltar (`scipy`, `scikit-image`, `onnxruntime`).
  Esperado: `python -c "import scipy, skimage, onnxruntime, diffusers"` sem erro.
- [ ] **Passo 2:** copiar `tools/hd_cena` e o que ele usa de `tools/hd_menu` para `C:\BBLIT2\remaster\`. Rodar
  `extrair` no `texdump.bin`. Esperado:
  - a contagem bate com a do desenho, para a data do dump;
  - nenhum aviso de corte, com o jogo fechado.
- [ ] **Passo 3:** pôr na receita as 8 descrições do B3 (`b2c.py`, `DESC`) nas assinaturas das 8 texturas. Rodar
  `gerar --so` nelas. Esperado:
  - cerca de 14 s por klein;
  - as klein iguais às K4 do B3 nas mesmas sementes. Se a semente do B3 não for a de `semente_de`, gravar a do B3 na
    receita.
- [ ] **Passo 4:** ajustar `LISA` e a `largura` da emenda olhando estas 8 e mais uma folha de texturas `repete`.
  Anotar os valores escolhidos no README. Esperado: a klein da `0000` (lajes que se repetem) com `emenda` menor ou igual
  à da Fiel.
- [ ] **Passo 5:** abrir a página e pedir ao Night que escolha as 8 com as teclas. Esperado:
  - os 8 BMPs em `bin\hd\cena`;
  - a receita com as 8 escolhas;
  - o retorno do Night sobre a página.
- [ ] **Passo 6:** trazer `receita.json` para `tools/hd_cena/receita.json` e fazer commit "B4: ferramenta no PC e as 8
  texturas do B2" (README, `.bat` e receita).

### Task 7: primeira rodada

- [ ] **Passo 1:** `folhas`. Escrevo as descrições por folha (`respostas_NN.json`), marcando `texto`, `personagem` e
  `animada`, e rodo `ler_descricoes`.
- [ ] **Passo 2:** combinar com o Night uma noite sem jogo nem Steam. Rodar `gerar.bat`. Esperado: no log, todas as
  descrições com Fiel e klein, e as que avisam emenda listadas.
- [ ] **Passo 3:** rodar `aplicar`. Ele grava os BMPs das texturas que já começam com a Fiel (placas, personagens e
  animações) e não roda o klein para elas. Esperado: no log, quantos BMPs foram gravados e nenhum "sem a candidata".
- [ ] **Passo 4:** trazer a receita e fazer commit "B4: primeira rodada (descrições e sementes)". A curadoria em si é o
  B5.
