# Tela "Carregar Jogo" em 16:9 — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a tela de carregar jogo (menu 7 do jogo) desenhada inteira pelo mod em 16:9, no estilo da imagem do Night, com a lista de jogos salvos do próprio jogo.

**Architecture:** como o menu principal 16:9: um script (`tools/hd_menu/carregar16x9.py`) monta um pacote em `bin\hd\carregar16x9\` a partir da imagem do Night (fundo limpo e ampliado, ícones, rótulos, título, setas, faixa da linha escolhida, `layout.ini`); o mod reconhece a tela pelos itens do jogo, guarda o texto que o jogo escreve em cada linha da lista, compõe a tela no tamanho da janela e traduz mouse e controle para os itens do jogo. Contas puras em `src/load16.c` (testadas no Linux); Windows/GDI em `src/bbfix.c`.

**Tech Stack:** C11 (MinGW i686 para a DLL, gcc no Linux para os testes), GDI (DIB section, DrawTextA com Lilita One), Python 3 com numpy, OpenCV, Pillow, onnxruntime (Real-ESRGAN anime 6B de `make_pack.py`), pytest.

**Spec:** `docs/superpowers/specs/2026-11-26-carregar-jogo-16x9-design.md`

## Global Constraints

- A imagem do Night, o pacote gerado e qualquer arquivo do jogo nunca entram no repositório; ficam no PC dele e em `/tmp`.
- Comentários e mensagens de log em português, no estilo do resto do código (log sem acentos).
- Sem a pasta `bin\hd\carregar16x9`, ou com a tela não reconhecida, o desenho fica exatamente como hoje.
- O jogo continua decidindo tudo (escolha, rolagem, carregar, apagar, voltar): o mod só desenha e traduz pontos.
- Imagem do Night: `/mnt/user-data/uploads/84329a45-image.jpg` (1344x756). Fonte: `bin\hd\letras\LilitaOne-Regular.ttf` (no Linux, `/tmp/fonts/LilitaOne-Regular.ttf`).
- Commits em nome do Night (Alessandro Dzindzik `<73620711+alexdzindzik@users.noreply.github.com>`) com as linhas `Co-Authored-By` e `Claude-Session` da sessão; nada de push.
- Referência de tela: 2560x1440 no PC do Night.

## Decisões deste plano (registradas para o Night)

- **Painel de vidro fica na imagem.** O painel escuro da imagem cobre o centro dos anéis (raios abaixo de ~145 px só existem sob ele), então não dá para tirá-lo e completar os anéis com confiança. O script tira só o que está escrito dentro dele (linhas, faixa, cenoura) e redesenha a borda clara fina em 2x por cima, nítida. O spec dizia "painel desenhado pelo mod": o resultado na tela é o mesmo, com menos risco.
- O fundo sai em 2x da imagem (2688x1512) e o mod o encaixa na janela como o menu principal (`m16_fit`).

## Review Focus

1. **Muitos jogos salvos (mais que as linhas do painel):** as setas rolam, as linhas mostram as entradas certas e a escolhida some da faixa quando sai da vista. Teste: `test_rows_follow_top_and_count` (Task 3).
2. **Apagar um jogo (Suprimir):** a lista encolhe; linhas que não existem mais somem da tela, sem texto antigo. Teste: `test_rows_trim_after_delete` (Task 3).
3. **Nome longo de fase** (as fases têm nomes maiores que "granwich"): o texto cabe no painel antes da cenoura (letra menor), nunca passa por cima dela. Teste: `test_row_text_scale_fits_width` (Task 3).
4. **Outras janelas (1920x1080, 3840x2160, 21:9):** o clique cai no mesmo item que o desenho mostra. Teste: `test_hit_matches_drawn_rects_at_several_sizes` (Task 3).
5. **Outra tela com lista** (salvar, configuração): o mod só assume a tela com a lista, "Carregar", "Voltar" e "Suprimir"; qualquer outro conjunto fica com o desenho normal. Teste: `test_match_rejects_other_menus` (Task 3).

---

### Task 1: Script — fundo limpo e recortes

**Files:**
- Create: `tools/hd_menu/carregar16x9.py`
- Modify: `tools/hd_menu/menu16x9.py` (só `render_label`: parâmetro de cores)
- Test: `tools/hd_menu/test_carregar16x9.py`

**Interfaces:**
- Consumes: de `menu16x9.py`: `ring_center`, `polar_fill`, `label_mask`, `erase`, `outline_sprite`, `premul`, `glow_sprite`, `render_label`; de `hud.py`: `write_bmp32`; de `make_pack.py`: `get_session`, `esrgan`.
- Produces: `REF_W, REF_H = 1344, 756`; `BOXES` (dicionário abaixo); `panel_content_mask(img, panel, sx=1.0) -> np.ndarray[bool]`; `clean_background(img) -> np.ndarray[uint8]` (mesmo tamanho, sem textos, faixa, cenoura, setas e rótulos); `upscale2(rgb, sess) -> np.ndarray[uint8]` (2x pelo Real-ESRGAN 4x reduzido por área; `sess=None` usa Lanczos, para os testes); `redraw_panel_border(img2x, panel2x, color, radius, width) -> np.ndarray[uint8]`.

Caixas na imagem de referência (x0, y0, x1, y1), medidas em 26/11 (o script escala por `sx = w / 1344`):

```python
BOXES = {
    'titulo': (330, 64, 966, 110),
    'painel': (295, 122, 990, 545),          # borda clara de ~3 px, cantos arredondados (raio ~12)
    'linhas': (340, 168, 960, 270),          # texto, faixa dourada e cenoura
    'seta_cima': (998, 120, 1048, 158), 'seta_baixo': (998, 511, 1048, 548),
    'icone_voltar': (222, 588, 338, 684), 'rotulo_voltar': (220, 688, 334, 732),
    'icone_suprimir': (622, 580, 720, 692), 'rotulo_suprimir': (598, 688, 748, 736),
    'icone_carregar': (950, 564, 1072, 692), 'rotulo_carregar': (932, 690, 1088, 742),
    'cenoura': (896, 180, 962, 250),
}
```

- [ ] **Step 1: Write the failing tests** (sintéticos, como em `test_menu16x9.py`: anéis `_rings`, painel escuro translúcido desenhado por cima, textos com `cv2.putText`)

```python
def test_panel_content_mask_takes_text_and_bar_not_glass():
    img, clean = _panel_scene()          # anéis + painel escuro 60% + duas linhas brancas + faixa dourada
    m = c.panel_content_mask(img, PANEL)
    changed = np.abs(img.astype(int) - clean.astype(int)).max(2) > 12
    assert (changed & ~m).sum() <= 0.01 * changed.sum()
    assert m.sum() < 0.25 * _area(PANEL)          # o vidro fica

def test_clean_inside_panel_matches_glass():
    img, clean = _panel_scene()
    out = c.inpaint_panel(img, c.panel_content_mask(img, PANEL))
    m = c.panel_content_mask(img, PANEL)
    assert np.abs(out[m].astype(int) - clean[m].astype(int)).mean() < 6

def test_upscale2_shape_and_range():
    up = c.upscale2(np.full((10, 12, 3), 128, np.uint8), None)
    assert up.shape == (20, 24, 3) and abs(int(up.mean()) - 128) <= 1

def test_border_redraw_is_crisp():
    img = np.zeros((200, 300, 3), np.uint8)
    out = c.redraw_panel_border(img, (20, 20, 280, 180), (150, 170, 200), 12, 3)
    assert out[100, 21].max() >= 140 and out[100, 30].max() == 0   # linha fina na borda, miolo intacto
```

- [ ] **Step 2: Run the tests to verify they fail**

Run: `cd tools/hd_menu && python3 -m pytest -q test_carregar16x9.py`
Expected: FAIL (`ModuleNotFoundError: carregar16x9`)

- [ ] **Step 3: Implement in `carregar16x9.py`**
  - `panel_content_mask(img, panel, sx)`: dentro do painel recuado da borda (8·sx px), o que difere do próprio vidro: `|img − medianBlur(img, 31)|` > 18 em algum canal, ou `r > b` (faixa e cenoura), crescido 3·sx px.
  - `inpaint_panel(img, mask)`: `cv2.inpaint(img, mask, 5, cv2.INPAINT_TELEA)` (o vidro é liso).
  - `clean_background(img)`: anéis fora do painel com `ring_center` (excluindo painel, título, botões e setas) + `erase` sobre a união de `label_mask` do título, dos três rótulos e das duas setas; para o rótulo "Suprimir" (ciano) o núcleo é `(g > b − 40) & (g > 150) & (r < g)` em vez de `r > b` — acrescente a `label_mask` um parâmetro opcional `core=None` (máscara já calculada) sem mudar o comportamento atual; depois `inpaint_panel` dentro do painel. Os ícones ficam no fundo (como no menu principal).
  - `upscale2`, `redraw_panel_border` como nas assinaturas.
  - `render_label(..., colors=None)` em `menu16x9.py`: `colors=(topo, base)` troca o degradê; `None` mantém o atual (os testes de `test_menu16x9.py` continuam passando).

- [ ] **Step 4: Run the tests**

Run: `cd tools/hd_menu && python3 -m pytest -q`
Expected: todos passam (os de `test_menu16x9.py` também).

- [ ] **Step 5: Look at the real image** — rode `clean_background` na imagem do Night e grave `/tmp/l16/fundo_limpo.png`; confira que não sobra texto, faixa, cenoura, setas ou rótulos e que não há emenda reta. Ajuste as caixas de `BOXES` se algo ficar de fora.

- [ ] **Step 6: Commit** (`tools/hd_menu/carregar16x9.py`, `tools/hd_menu/test_carregar16x9.py`, `tools/hd_menu/menu16x9.py`)

### Task 2: Script — peças desenhadas, layout e pasta do pacote

**Files:**
- Modify: `tools/hd_menu/carregar16x9.py`, `tools/hd_menu/README.md`
- Test: `tools/hd_menu/test_carregar16x9.py`

**Interfaces:**
- Consumes: Task 1.
- Produces: `build_carregar16x9(ref_path, bin_dir, font_path, log=print) -> str` (pasta gravada) e os arquivos de `bin\hd\carregar16x9\`: `fundo.bmp` (24/32 bits opaco, 2x), `icone_K.bmp`, `brilho_K.bmp`, `rotulo_K.bmp`, `rotulo_K_hl.bmp` (K = 0 Voltar, 1 Suprimir, 2 Carregar), `rotulo_1_off.bmp` (Suprimir apagado), `titulo.bmp`, `seta_cima.bmp`, `seta_baixo.bmp`, `seta_cima_off.bmp`, `seta_baixo_off.bmp`, `faixa.bmp`, `cenoura.bmp` (32 bits, alfa pré-multiplicado) e `layout.ini`:

```ini
[fundo]
w=2688
h=1512
[painel]
ret=590,244,1980,1090
[linhas]
x=744            ; início do texto
fim=1780         ; fim do texto (antes da cenoura)
y=356            ; centro da 1ª linha
passo=92
n=8              ; linhas que cabem no painel
letra=44         ; altura das maiúsculas em px do fundo
faixa=700,312    ; canto da faixa na 1ª linha
cenoura=1792,340 ; canto da cenoura na 1ª linha
[titulo]
pos=660,128
[setas]
cima=1996,240
baixo=1996,1022
[botao0]
nome=Voltar
icone=...
brilho=...
rotulo=...
rotulo_hl=...
area=...
```

(valores acima são os da imagem de referência em 2x; o script calcula todos a partir de `BOXES`. `[botao1]` tem também `rotulo_off=`.)

- [ ] **Step 1: Write the failing tests**

```python
@needs_font
def test_layout_has_every_key_and_rows_fit_the_panel(tmp_path):
    out = c.build_carregar16x9(_synthetic_ref(tmp_path), str(tmp_path), FONT, log=lambda *a: None)
    L = _read_ini(os.path.join(out, 'layout.ini'))
    x0, y0, x1, y1 = L['painel']['ret']
    assert x0 < L['linhas']['x'] < L['linhas']['fim'] < L['linhas']['cenoura'][0] < x1
    assert y0 < L['linhas']['y'] - L['linhas']['passo'] // 2
    assert L['linhas']['y'] + (L['linhas']['n'] - 0.5) * L['linhas']['passo'] <= y1
    assert [L['botao%d' % k]['nome'] for k in range(3)] == ['Voltar', 'Suprimir', 'Carregar']

@needs_font
def test_sprites_are_premultiplied(tmp_path):
    out = c.build_carregar16x9(_synthetic_ref(tmp_path), str(tmp_path), FONT, log=lambda *a: None)
    for n in ('faixa', 'cenoura', 'seta_cima', 'titulo', 'rotulo_1_off'):
        a = _read_bmp32(os.path.join(out, n + '.bmp'))
        assert (a[..., :3].astype(int) <= a[..., 3:4].astype(int) + 1).all()
```

(`_synthetic_ref` grava uma imagem 1344x756 sintética com anéis, painel, textos e ícones nas posições de `BOXES`.)

- [ ] **Step 2: Run to verify failure** — `python3 -m pytest -q test_carregar16x9.py` → FAIL (`build_carregar16x9` não existe).

- [ ] **Step 3: Implement**
  - Rótulos: `render_label` com a altura de letra dos rótulos da imagem (mesma para os três); Voltar e Carregar no degradê laranja atual; Suprimir em ciano (`colors=((150, 235, 255), (40, 170, 230))`), `rotulo_1_off` em azul acinzentado (`colors=((95, 120, 150), (70, 90, 120))`).
  - Título: "Selecione o jogo salvo e clique em Carregar" em creme (`colors=((250, 240, 215), (235, 220, 185))`).
  - Faixa: dourada (225, 170, 70), largura `fim − x + 2·margem`, altura = `passo`, alfa 0,55 no centro caindo a 0 nas pontas (últimos 18% de cada lado) e com borda de 6 px em cima e embaixo.
  - Setas: triângulos creme (245, 235, 210) com contorno marrom-escuro de 3 px, do tamanho das da imagem em 2x; versões `_off` com alfa 35%.
  - Ícones e cenoura: `outline_sprite` na imagem original, ampliados com `upscale2` (alfa por Lanczos); brilho com `glow_sprite`.
  - Fundo: `clean_background` → `upscale2` → `redraw_panel_border` (cor medida na borda da imagem, raio 12·2, largura 3·2).
  - `n` = quantas linhas de `passo` cabem no painel a partir da 1ª, com a margem de baixo da imagem.
  - CLI: `python carregar16x9.py <imagem> <pasta bin> [fonte]`, como `menu16x9.py`.
  - README da pasta: seção "Tela de carregar em 16:9 (0.15)", com o comando e o que cada arquivo é.

- [ ] **Step 4: Run all tool tests** — `python3 -m pytest -q` → passam.

- [ ] **Step 5: Gerar o pacote real** em `/tmp/l16/bin` com a imagem do Night e montar uma prévia (`/tmp/l16/previa.png`): fundo + faixa e cenoura na 1ª linha + duas linhas de texto em Lilita + setas + botões, para comparar com a imagem dele lado a lado. Corrigir o que destoar antes de seguir.

- [ ] **Step 6: Commit** (script, testes, README da pasta).

### Task 3: Contas puras do mod (`src/load16.c`)

**Files:**
- Create: `src/load16.h`, `src/load16.c`, `tests/test_load16.c`
- Modify: `build.sh` (teste novo antes da DLL; `src/load16.c` na DLL)

**Interfaces:**
- Consumes: `M16_RECT`, `M16_FIT`, `m16_fit`, `M16_GITEM` de `src/menu16.h`.
- Produces:

```c
#define L16_BUTTONS 3
#define L16_ROWS 16
typedef struct {
    int w, h;
    M16_RECT panel;
    int row_x, row_end, row_y, row_pitch, row_n, row_cap;   // [linhas]
    int bar_x, bar_y, carrot_x, carrot_y;                   // cantos na 1ª linha
    int title_x, title_y, up_x, up_y, down_x, down_y;
    struct { char name[32]; int icon_x, icon_y, glow_x, glow_y, lbl_x, lbl_y, hl_x, hl_y, off_x, off_y; M16_RECT area; } b[L16_BUTTONS];
} L16_LAYOUT;
int l16_parse(const char *text, L16_LAYOUT *L);            // 1 = layout completo
// itens do menu atual: 1 quando há uma lista (tipo 7) visível e os itens "Carregar" (4), "Voltar" (4) e "Suprimir" (0),
// e nenhum outro clicável fora as duas setas da lista (tipo 4 sem nome útil); map[k] = índice em g do botão k,
// *list = índice da lista
int l16_match(const L16_LAYOUT *L, const M16_GITEM *g, int n, int *map, int *list);
enum { L16_NONE = 0, L16_ROW, L16_UP, L16_DOWN, L16_BUTTON };
int l16_hit(const L16_LAYOUT *L, M16_FIT f, int sw_up, int sh_up, int x, int y, int *idx);  // idx: linha ou botão
void l16_row_rect(const L16_LAYOUT *L, M16_FIT f, int r, M16_RECT *out);                   // linha r na janela
typedef struct { char text[L16_ROWS][96]; unsigned char sel[L16_ROWS], has[L16_ROWS]; int top, count; } L16_ROWSET;
void l16_rows_set(L16_ROWSET *s, int r, const char *text, int n, int selected);            // linha visível r
void l16_rows_view(L16_ROWSET *s, int top, int count, int visible);                         // apaga o que saiu
int l16_is_selected(unsigned long colorref);   // o jogo escreve a escolhida em branco
int l16_split_pct(const char *s);              // início da parte ", NN%" final, ou -1
double l16_text_scale(int text_w, int avail_w);   // 1 ou menos, para caber
```

(`sw_up`/`sh_up` = tamanho das setas em px do fundo, para a área de clique.)

- [ ] **Step 1: Write the failing tests** — os cinco do Review Focus mais o básico:

```c
static void test_parse_reference_layout(void);          // texto do layout.ini da Task 2 → campos certos
static void test_match_rejects_other_menus(void);       // menu principal (5 imagens) → 0; lista sem "Carregar" → 0;
                                                         // tela de carregar + outro clicável visível → 0; a certa → 1
static void test_hit_matches_drawn_rects_at_several_sizes(void);  // 2560x1440, 1920x1080, 3840x2160, 3440x1440:
                                                         // o centro de l16_row_rect(r) dá L16_ROW r; o centro de cada
                                                         // área de botão dá L16_BUTTON k; um canto vazio dá L16_NONE
static void test_rows_follow_top_and_count(void);        // count 12, top 3, 8 visíveis: set nas linhas 0..7; depois
                                                         // view(top 5): has[] das linhas 6,7 zerado até o jogo reescrever
static void test_rows_trim_after_delete(void);           // count 2 → 1: has[1] == 0
static void test_row_text_scale_fits_width(void);        // l16_text_scale(1200, 1000) == 1000.0/1200; (800, 1000) == 1
static void test_selected_color_and_pct(void);           // 0xFFFFFF → 1; 0xFF9933 (azul do jogo, BGR) → 0;
                                                         // l16_split_pct("granwich, 11/25/26, 09:57:06, 0%") aponta para "0%"
```

- [ ] **Step 2: Run** `gcc -std=c11 -O2 -Wall -Wextra -o build/test_load16 tests/test_load16.c src/load16.c src/menu16.c -lm && build/test_load16` → falha de link (funções não existem).

- [ ] **Step 3: Implement `src/load16.c`** (sem Windows; `l16_hit` usa as mesmas contas de `l16_row_rect` e da área dos botões, para o desenho e o clique nunca divergirem; `l16_rows_view` zera `has` quando `top` ou `count` mudam e das linhas `r` com `top + r >= count`).

- [ ] **Step 4: Run** → `N/N verificações ok`; `bash build.sh` compila tudo sem avisos.

- [ ] **Step 5: Commit** (`src/load16.[ch]`, `tests/test_load16.c`, `build.sh`).

### Task 4: Mod — reconhecer a tela, guardar as linhas e desenhar

**Files:**
- Modify: `src/bbfix.c` (ao lado do código `m16_*`; `present_2d` e `h_DrawTextA`)

**Interfaces:**
- Consumes: Task 3; `fe_menu()`, `M16_IMG`, `m16_bmp32`, `m16_bmp_any`, `m16_scale`, `m16_over`, `m16_fit`, `g_lilita`, o padrão de `m16_load`/`m16_cache`/`m16_present`.
- Produces: `static int l16_scan(void)` (tela reconhecida: preenche itens, lista, botão realçado, estado do Suprimir), `static int l16_present(HDC dc)` (chamada em `present_2d` logo depois de `m16_present`), `static void l16_text(HDC d, const char *t, int n, const RECT *rc)` (chamada em `h_DrawTextA` quando o texto cai numa linha da lista da tela reconhecida), e os globais `g_l16` (layout), `g_l16_rows` (`L16_ROWSET`), `g_l16_map[L16_BUTTONS]`, `g_l16_list`, `g_l16_hover`.

- [ ] **Step 1: Descobrir no jogo (log com debug=1)** — registrar uma vez por texto, na tela de carregar: `GetTextColor` de cada linha da lista e do rótulo "Suprimir", com e sem jogo escolhido, e o `+0xac` do item Suprimir nos dois casos. Compilar, instalar no PC, abrir a tela, escolher um jogo, ler o log. Anotar as cores no comentário de `l16_is_selected` e ajustar o teste da Task 3 se o branco não for 0xFFFFFF.
- [ ] **Step 2: Implementar `l16_load`/`l16_scan`/`l16_cache`/`l16_present`/`l16_text`.** Linhas: Lilita One em `row_cap` px de maiúscula (escala `f.s`), branco com sombra escura de 2 px; a parte da porcentagem em azul claro (110, 200, 255); a escolhida em dourado (255, 205, 90) sobre `faixa.bmp`, com `cenoura.bmp`; letra menor por `l16_text_scale` quando passa de `row_end`. Setas `_off` quando a lista não rola para aquele lado (`top == 0` / `top + n >= count`). Botão sob o cursor: brilho + ícone 6% maior + `rotulo_hl`; Suprimir apagado usa `rotulo_off`. Título por cima do fundo. Log: `"tela de carregar 16:9: pacote com %d linhas, fundo %dx%d"` e `"tela de carregar 16:9: imagens prontas para %dx%d (escala %.3f)"`.
- [ ] **Step 3: Build** `bash build.sh` → sem avisos, todos os testes ok.
- [ ] **Step 4: Verificar no PC** (pacote da Task 2 copiado para `C:\BBLIT2\bin\hd\carregar16x9`, DLL nova): abrir Carregar Jogo, captura da área de trabalho (o F12 não funciona nas telas 2D), comparar com a imagem do Night; escolher cada linha e ver a faixa seguir; sem a pasta, a tela de hoje.
- [ ] **Step 5: Commit** (`src/bbfix.c`).

### Task 5: Mod — mouse, teclado e controle

**Files:**
- Modify: `src/bbfix.c` (`game_proc` ao lado de `m16_map`; `fe_*` ao lado de `m16_fe_fix`)

**Interfaces:**
- Consumes: Tasks 3 e 4 (`l16_hit`, `l16_row_rect`, `g_l16_map`, `g_l16_list`).
- Produces: `static int l16_map(int *x, int *y)` (ponto da janela → ponto do jogo: linha r → centro da linha `top + r` da lista do jogo (`x + w/2`, `y + r·22 + 11`); setas e botões → centro do item; fora → `4,4`) e `static void l16_fe_fix(FEITEM *v, int n)` (posições novas para o cursor do controle: cada linha visível, setas e botões no lugar desenhado).

- [ ] **Step 1: Implementar** `l16_map` (chamado depois de `m16_map` em `game_proc`) e `l16_fe_fix` (chamado depois de `m16_fe_fix`).
- [ ] **Step 2: Build** → sem avisos.
- [ ] **Step 3: Verificar no PC**: clique em cada linha, nas setas e nos três botões; setas do teclado e controle passando por linhas e botões; "Voltar" volta ao menu principal; "Carregar" carrega o jogo escolhido (o salvo das 20:18).
- [ ] **Step 4: Commit** (`src/bbfix.c`).

### Task 6: Documentação e revisão final

**Files:**
- Modify: `CHANGELOG.md` (0.15), `README.md` (recursos e chaves), `tools/hd_menu/README.md` (se faltar algo da Task 2)

- [ ] **Step 1:** CHANGELOG 0.15: entrada "Tela de carregar jogo em 16:9 (opcional)", no tom da entrada do menu principal; README: a pasta `hd\carregar16x9` e o comando do script.
- [ ] **Step 2:** `bash build.sh` e `python3 -m pytest -q tools/hd_menu` → tudo ok.
- [ ] **Step 3:** Revisão do ramo inteiro por um revisor novo (Fable), com o spec, este plano e a seção Review Focus.
- [ ] **Step 4:** Commit (docs).
