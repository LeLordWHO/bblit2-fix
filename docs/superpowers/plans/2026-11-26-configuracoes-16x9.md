# Tela Configuração 16:9 — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a tela de Configuração do início (menu 1) desenhada em 16:9 a partir da arte 2 do Night, com o mesmo realce,
mouse e controle do menu principal.

**Architecture:** o caminho do `menu16x9.py` vira uma função para qualquer tela "ícones com nome" (`build_screen`), e
o `config16x9.py` só descreve a arte. No mod, o código `m16_*` passa de um pacote para vários (`menu16x9`,
`config16x9`), escolhidos por uma conta pura (`m16_pick`) a cada quadro de menu.

**Tech Stack:** C (mingw, `build.sh` roda os testes C), Python 3 (numpy, OpenCV, Pillow, onnxruntime p/ Real-ESRGAN),
pytest.

**Spec:** `docs/superpowers/specs/2026-11-26-configuracoes-16x9-design.md`

## Global Constraints

- Nada do jogo nem da arte no repositório; o pacote vai para `bin\hd\config16x9` na pasta do jogo.
- O jogo por dentro não muda: o mod só desenha e traduz mouse/controle (como o menu principal).
- Real-ESRGAN local (cache `tools/hd_menu/cache`); nos testes, Lanczos (`sess=None`).
- Nomes do jogo, exatos: `Controles`, `Vídeo` (cp1252), `Som`, `Voltar`; o `Idioma` escondido fica fora.
- `layout.ini` no formato do menu principal, gravado em latin-1 com CRLF.
- Rótulo realçado = mesmo desenho do normal em amarelo claro, sem halo (`render_label(hl=True)`).
- Luz fraca do disco do meio fica no fundo; sai só o brilho amarelo colado na TV (decisão registrada no spec).
- Liga/desliga: `[video] menu_hd` (o mesmo do menu principal).
- Commits no nome do Night (Alessandro Dzindzik <73620711+alexdzindzik@users.noreply.github.com>), com as linhas
  Co-Authored-By / Claude-Session; sem push.

## Review Focus

- Trocar de tela (início → Configuração → início) com o mouse parado sobre um item: o realce e o cache devem ser os do
  pacote certo, sem um quadro com imagens do outro pacote.
- Só um dos dois pacotes presente (ex.: só `menu16x9`): a tela sem pacote fica no desenho normal, a outra continua 16:9.
- Telas de dentro (Controles, Vídeo, Som) e a pausa: nenhum pacote pode casar com elas (nomes diferentes / outros
  clicáveis) — desenho normal.
- Janela de outro tamanho (1920x1080, 3840x2160): os dois caches refeitos por tamanho, sem misturar.
- `menu16x9.py` depois da troca para `build_screen`: o pacote do menu principal sai idêntico byte a byte.

---

### Task 1: `build_screen` — o caminho do menu principal para qualquer tela

**Files:**
- Modify: `tools/hd_menu/menu16x9.py` (constantes viram `MENU = {...}`; `build_menu16x9` chama `build_screen`)
- Test: `tools/hd_menu/test_menu16x9.py`

**Interfaces:**
- Produces: `build_screen(spec: dict, ref_path: str, bin_dir: str, font_path: str, log=print, cache=None) -> str`
  (pasta gravada). `spec` com as chaves: `ref` (w, h), `items` (lista de (nome no jogo, rótulo, caixa do ícone, caixa
  do rótulo)), `content` (caixas que não são anel), `glow_item` (índice ou None), `out` (nome da pasta em `hd`),
  `title` (None ou dict `text`, `box`, `colors`), `upscale` (bool), `log` (prefixo das mensagens, ex. `'menu 16:9'`).
- Produces: `MENU` (spec do menu principal, valores atuais de `ITEMS`, `CONTENT`, `GLOW_ITEM`, `REF_W/H`).

- [ ] **Step 1: Regressão de referência.** Antes de mexer, guardar o md5 de cada arquivo de `/tmp/m16/bin7/hd/menu16x9`
  (gerado com o código atual e a referência do Night). Expected: 22 arquivos.
- [ ] **Step 2: Teste que falha:** `test_build_screen_writes_the_pack(tmp_path)` — imagem sintética 1344x756 de anéis
  (`_rings`), spec com 2 itens (`'A'`, `'B'`, círculos desenhados nas caixas dos ícones, texto nas dos rótulos),
  `upscale=False`, `title=None`; assert: `layout.ini` com `[item0]`, `[item1]`, `nome=A`, `w=1344`; arquivos
  `fundo.bmp`, `icone_0.bmp`, `brilho_1.bmp`, `rotulo_1_hl.bmp` existem. Run: `python3 -m pytest -q test_menu16x9.py -k build_screen` → FAIL (`build_screen` não existe).
- [ ] **Step 3: Implementar** `build_screen` movendo o corpo de `build_menu16x9` (escala das caixas por `w/ref_w`,
  `h/ref_h`; pasta `spec['out']`; mensagens com `spec['log']`); `build_menu16x9(ref, bin, font, log=print)` vira
  `build_screen(MENU, ...)`. `upscale` e `title` entram na Task 2 (aqui: se presentes, `NotImplementedError`).
- [ ] **Step 4:** pytest inteiro passa; gerar de novo o menu principal com a referência
  (`/mnt/user-data/uploads/8fd64e7d-image.png` → `/tmp/m16/bin8`) e comparar md5 com o Step 1. Expected: todos iguais.
- [ ] **Step 5: Commit** `Menus 16:9: caminho do menu principal vira build_screen (qualquer tela de ícones)`.

### Task 2: `config16x9.py` — a descrição da arte, ampliação e título

**Files:**
- Modify: `tools/hd_menu/menu16x9.py` (`build_screen`: `upscale`, `title`)
- Create: `tools/hd_menu/config16x9.py`, `tools/hd_menu/test_config16x9.py`

**Interfaces:**
- Consumes: `build_screen`, `upscale2(rgb, sess)` e `get_session(cache)` (de `carregar16x9` / `make_pack`),
  `render_label(text, cap_px, font_path, hl, max_w, colors)`, `label_mask`.
- Produces: `CONFIG` (spec) e `build_config16x9(ref_path, bin_dir, font_path, log=print, cache=None) -> str`.

Valores da arte (referência 1344x756; medidos na imagem, o implementador pode ajustar alguns px):

| Parte | Caixa (x0, y0, x1, y1) |
|---|---|
| título "Configurações" | (385, 65, 960, 182) |
| Controles: ícone / rótulo | (298, 316, 442, 500) / (270, 528, 444, 584) |
| Vídeo: ícone / rótulo | (598, 303, 750, 502) / (616, 526, 747, 584) |
| Som: ícone / rótulo | (870, 348, 1087, 492) / (932, 530, 1020, 580) |
| Voltar: ícone / rótulo | (226, 601, 334, 687) / (212, 700, 332, 752) |

`glow_item = 1` (Vídeo); `content = []` (só anéis fora das caixas); título com `colors=((255, 236, 150), (245, 190, 55))`
e o contorno padrão do `render_label`; `upscale=True`; `out='config16x9'`; `log='configuracao 16:9'`.

- [ ] **Step 1: Testes que falham** em `test_config16x9.py`:
  - `test_names_are_the_games()`: `[i[0] for i in CONFIG['items']] == ['Controles', 'Vídeo', 'Som', 'Voltar']`.
  - `test_boxes_inside_and_labels_below_icons()`: toda caixa dentro de 1344x756; para cada item, `rótulo.y0 >= ícone.y1 - 4`.
  - `test_build_on_synthetic_art(tmp_path)` (pula sem a fonte): arte sintética 1344x756 com anéis, círculos nas caixas
    dos ícones, texto nas dos rótulos e no título; `build_config16x9(..., cache=None)`; assert `fundo.bmp` 2688x1512,
    `layout.ini` com `w=2688`, 4 itens, `nome=V\xedeo` em latin-1; o título apagado e redesenhado: na caixa do título
    (x2) há pixels com cor do degradê (R>200, G>150, B<120) e nenhum pixel do texto sintético (cor usada no texto).
  Run: `python3 -m pytest -q test_config16x9.py` → FAIL (módulo não existe).
- [ ] **Step 2: Implementar** em `build_screen`: `upscale` amplia a imagem 2x antes de tudo (`upscale2` com a sessão do
  `cache`, ou Lanczos) e as caixas escalam pelo tamanho novo; `title`: `label_mask` da caixa do título entra no que é
  apagado, e depois do `erase` o título de `render_label(text, cap, font, False, max_w=largura da caixa, colors=...)`
  vai por cima do fundo, centrado na caixa (cap = 0,62 × altura da caixa sem a perna, como os rótulos). Criar
  `config16x9.py` com `CONFIG`, `build_config16x9` e `__main__` como os outros scripts.
- [ ] **Step 3:** `python3 -m pytest -q` (tudo) passa; menu principal ainda idêntico ao Step 1 da Task 1.
- [ ] **Step 4: Commit** `Configuração 16:9: script monta o pacote a partir da arte`.

### Task 3: `m16_pick` — qual pacote vale para a tela

**Files:**
- Modify: `src/menu16.h`, `src/menu16.c`
- Test: `tests/test_menu16.c`

**Interfaces:**
- Produces: `int m16_pick(const M16_LAYOUT *const *packs, int np, const M16_GITEM *g, int n, int *map);` → índice do
  primeiro pacote (não NULL) cujo `m16_match` aceita a tela, `map` preenchido para ele; -1 se nenhum.

- [ ] **Step 1: Teste que falha** `test_pick()`: pacote 0 = itens do menu principal (`1 jogador` … `Sair`), pacote 1 =
  `Controles`, `Vídeo`, `Som`, `Voltar`. Tela do log de 26/11 (menu 1: os 4 visíveis + `Idioma` tipo 4 invisível) →
  1 e `map` = {0,1,2,4}; tela do menu 0 → 0; tela do menu 1 com `Idioma` visível → -1; `packs[0] = NULL` e tela do
  menu 1 → 1; `np = 0` → -1. Run: `bash build.sh` → falha de compilação (`m16_pick` não existe).
- [ ] **Step 2: Implementar** `m16_pick` com `m16_match`.
- [ ] **Step 3:** `bash build.sh` → `test_menu16` todas as verificações ok.
- [ ] **Step 4: Commit** `Menus 16:9: conta pura que escolhe o pacote da tela`.

### Task 4: mod com vários pacotes

**Files:**
- Modify: `src/bbfix.c` (bloco `m16_*`, ~5630–5800)

**Interfaces:**
- Consumes: `m16_pick`.
- Produces: `M16_PACK` (pasta, layout, estado, imagens, cache por pacote) em `g_m16p[2]` = `{"menu16x9", "config16x9"}`;
  `g_m16_cur` (pacote da tela atual, -1 = nenhum) definido por `m16_scan`; `m16_present`, `m16_map`, `m16_fe_fix`
  usam `g_m16p[g_m16_cur]`. `m16_read(pack, name, …)` lê de `hd\<pasta>`. O DIB de saída é um só.

- [ ] **Step 1:** trocar as globais `g_m16`, `g_m16_state`, `g_m16_src`, `g_m16c` por `M16_PACK g_m16p[2]`; `m16_load`
  carrega cada pacote uma vez (estado por pacote; log `"<pasta>: pacote com %d itens"`); `m16_scan` monta `M16_GITEM`
  como hoje e chama `m16_pick` com os pacotes carregados; `m16_cache` e o desenho por pacote (o cache de um não apaga o
  do outro). Logs de realce com o nome da pasta.
- [ ] **Step 2:** `bash build.sh` sem avisos; todos os testes ok.
- [ ] **Step 3: Commit** `Menus 16:9: o mod aceita vários pacotes (menu principal e Configuração)`.

### Task 5: pacote real, no PC do Night, e documentação

**Files:**
- Modify: `CHANGELOG.md` (0.15), `README.md` (linha das telas 16:9), `tools/hd_menu/README.md` (seção nova)

- [ ] **Step 1:** gerar o pacote com a arte e o Real-ESRGAN:
  `build_config16x9('/mnt/user-data/uploads/116ca5f6-image.jpg', '/tmp/c16/bin', '/tmp/fonts/LilitaOne-Regular.ttf', cache='/home/claude/esr')`
  (em segundo plano, ~3 min); conferir a prévia (fundo + ícones + rótulos, e um item realçado) e o disco do meio sem o
  brilho colado na TV.
- [ ] **Step 2:** fechar o jogo, copiar a DLL e `bin\hd\config16x9` com nomes únicos, conferir md5.
- [ ] **Step 3: Verificar no PC:** abrir Configuração pelo início; captura de tela (2D: captura da área de trabalho)
  parada e com o mouse em cada item; controle (I/K/J/L/U do debug) andando pelos 4 itens e entrando no Vídeo e
  voltando; Voltar leva ao início, que continua 16:9; as telas de dentro ficam no desenho normal. Log: `config16x9:
  pacote com 4 itens`, realce por item.
- [ ] **Step 4:** CHANGELOG (Configuração 16:9 opcional, como o menu principal), README e `tools/hd_menu/README.md`
  (uso do `config16x9.py`, arte do usuário fora do repositório).
- [ ] **Step 5: Commit** `Configuração 16:9: README e histórico`; revisão Fable da branch desde `ee27156`.
