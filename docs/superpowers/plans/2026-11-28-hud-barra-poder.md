# Barra do poder com moldura (HUD novo, 0.15.1): plano de implementação

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: superpowers:subagent-driven-development (recomendado) ou superpowers:executing-plans, tarefa por tarefa. Os passos usam caixas (`- [ ]`) para acompanhar.

**Objetivo:** a barra do poder de cada personagem passa a aparecer no HUD novo com moldura dourada fina e preenchimento azul. A moldura só aparece enquanto há poder, e a ponta azul sai de baixo do medalhão.

**Arquitetura:**
- **Gerador:** `tools/hd_menu/hud_medalhao.py`, roda no PC do jogador. Para cada personagem, ele grava três arquivos em `bin\hd\hud\medalhao`:
  - uma **imagem de moldura do poder** `p_<silhueta>.bmp`, do mesmo tamanho da moldura nova da silhueta;
  - um `p_<silhueta>.txt` com a distância da linha do poder;
  - um **preenchimento azul** `q_<preenchimento>.bmp`.
- **Mod (`src/bbfix.c`):**
  - desenha `p_` no mesmo quad, já alargado, da silhueta, no `h_End` dela e antes do medalhão, só quando a word +2 do registro do poder for maior que 0;
  - reconhece o preenchimento do poder pela posição em relação à silhueta e troca a textura dele por `q_`.
- **Contas puras:** ficam em `src/hud_math.c`.
- **Decisões do construtor que já ficam fixadas aqui:**
  - a moldura é uma sobreposição do tamanho da silhueta, então não precisa de quad nem `.txt` de posição próprios;
  - o afinamento da barra vem pronto na textura `q_` (faixa de 3/4 da altura, com transparência em cima e embaixo), então o mod não muda a geometria do jogo nem a dos quadros extras.

**Tecnologia:** C11 (i686 MinGW, OpenGL 1.x) e Python 3 com numpy/cv2. Os testes em C usam gcc do Linux; os testes em Python usam pytest.

**Desenho:** `docs/superpowers/specs/2026-11-28-hud-barra-poder-design.md`

**Pré-requisito:** a correção do HUD piscando (quadros extras), feita num ramo próprio, precisa ser incorporada a este ramo antes da Tarefa 5. As Tarefas 1–4 não dependem dela.

## Restrições globais

- Nenhuma imagem ou arquivo do jogo no repositório; os testes usam imagens sintéticas.
- A jogabilidade não muda: o mod só troca textura e acrescenta um desenho.
- Vale só com `[hud] style=1` e com os arquivos `p_`/`q_` presentes. Sem eles, ou com `style=0`, a barra do poder fica exatamente como hoje.
- Registros do poder no jogo: Pernalonga `0x4cf1d8`, Taz `0x4cf1e8`. A largura mostrada é a word em +2 (`0x4cf1da`, `0x4cf1ea`); -1 quer dizer "não iniciada".
- Silhuetas: `6153c0570df99ae9` (Pernalonga, lado `left`) e `3ff28889dc2f9625` (Taz, lado `right`).
- Preenchimentos: `16463c6abc682e5c` (Pernalonga) e `6da516a4789678d7` (Taz, espelhado).
- Linha do poder: **54 px da tela em 1440** abaixo da linha da vida (9 unidades da base × 6 px).
- Azul A1: **(20,70,200)** na ponta do medalhão e **(110,215,255)** na ponta de fora. No Taz, espelhado.
- Interior da moldura do poder: **3/4** da altura visível do preenchimento da vida (`BAR_H` = 31,5 px). Bordas iguais às da vida (`BW` = 6, `BW_OUT` = 3). Sem divisórias.
- Comentários, nomes de log e mensagens em PT-BR, sem acento nas mensagens do log (como as que já existem).
- Commits em nome do Night, com as linhas de coautoria da sessão.

## Foco da revisão

1. **Dano com o poder ativo.** A vida pisca e some em quadros alternados, e o preenchimento do poder tem de continuar sendo reconhecido como poder sem a vida no quadro. Teste na Tarefa 3: `test_power_is_without_life`.
2. **HUD deslizando** (entrando ou saindo da tela). O reconhecimento é relativo à silhueta do mesmo quadro, nunca a um y fixo da tela. Teste na Tarefa 3: `test_power_is_follows_silhouette`.
3. **Pacote antigo sem `p_`/`q_`.** Nada muda e o log avisa uma vez. Verificado na Tarefa 4 (passo de conferência do log) e na Tarefa 5.
4. **Eixo y do Taz e eixo invertido** (`ay` negativo, t = 0 embaixo da imagem). Teste na Tarefa 3: `test_power_is_flipped_axis`.
5. **Poder acabando com o HUD na tela.** Largura 0 ou -1 esconde a moldura. Teste na Tarefa 3: `test_power_visible`.

---

### Task 1 (Tarefa 1): preenchimento azul do poder (gerador)

**Arquivos:**
- Modificar: `tools/hd_menu/hud_medalhao.py`, com constantes junto de `COL` e a função depois de `fill_texture`.
- Teste: `tools/hd_menu/test_hud_medalhao.py`

**Interfaces:**
- Produz: `POWER_L = (20, 70, 200)`, `POWER_R = (110, 215, 255)`, `POWER_H = 0.75`, `POWER_DY_PX = 54.0`, e `power_fill_texture(mirror=False) -> np.ndarray` (32x512x4, uint8, RGBA não pré-multiplicado, como `fill_texture`).

- [ ] **Passo 1: teste que falha**

```python
def test_power_fill_texture():
    for mir in (False, True):
        im = hm.power_fill_texture(mir)
        assert im.shape == (32, 512, 4)
        a = im[..., 3]
        rows = np.nonzero(a[:, 256] > 128)[0]                     # faixa opaca no meio da barra
        vis = hm.BAR_H / hm.FILL_QH * 32                           # linhas visíveis do quad (3/4 de cima)
        assert abs(len(rows) - hm.POWER_H * vis) <= 2             # 3/4 da altura visível
        assert abs((rows[0] + rows[-1]) / 2 - vis / 2) <= 1.5     # centrada na parte visível
        assert a[0, 256] == 0 and a[31, 256] == 0                  # transparente em cima e embaixo
        mid = int((rows[0] + rows[-1]) / 2) + 2                    # abaixo do brilho
        x0, x1 = int(hm.U0 * 512) + 4, int(hm.U1 * 512) - 4
        near, far = (x1, x0) if mir else (x0, x1)                  # ponta do medalhão
        assert im[mid, near, 2] > im[mid, near, 0] + 100           # azul
        assert im[mid, far, 1] > im[mid, near, 1] + 60             # clareia para ciano na ponta de fora
        g = im[mid, x0:x1, :3].astype(int).sum(1)
        assert np.all(np.abs(np.diff(g)) < 12)                     # sem divisórias: degradê contínuo
```

- [ ] **Passo 2: rodar e ver falhar**

Rodar: `cd tools/hd_menu && python3 -m pytest -q test_hud_medalhao.py -k power_fill`
Esperado: FALHA com `AttributeError: ... power_fill_texture`.

- [ ] **Passo 3: implementar `power_fill_texture(mirror=False)`**

- Mesma grade e mesmo mapeamento U0..U1 de `fill_texture`.
- Degradê de `POWER_L` a `POWER_R` ao longo de `s`, com `s` espelhado no Taz.
- O mesmo brilho de `fill_texture`, aplicado em relação à faixa nova.
- Alfa = faixa de altura `POWER_H * BAR_H`, centrada em `BAR_H / 2`.

- [ ] **Passo 4: rodar e ver passar**

Rodar: `cd tools/hd_menu && python3 -m pytest -q test_hud_medalhao.py`
Esperado: todos passam, os 19 de antes mais o novo.

- [ ] **Passo 5: commit**

```bash
git add tools/hd_menu/hud_medalhao.py tools/hd_menu/test_hud_medalhao.py
git commit -m "HUD novo: preenchimento azul da barra do poder (gerador)"
```

### Task 2 (Tarefa 2): moldura do poder com a ponta azul, e o pacote (gerador)

**Arquivos:**
- Modificar: `tools/hd_menu/hud_medalhao.py` (`power_frame_texture`, `power_place`, `build_medalhao_pack`, `preview`)
- Teste: `tools/hd_menu/test_hud_medalhao.py`

**Interfaces:**
- Consome: constantes da Tarefa 1.
- Produz:
  - `power_place(info) -> float`: `dy` = `POWER_DY_PX / (info['px'][1] * info['h'])`, isto é, a linha do poder abaixo da linha da vida em frações da altura da silhueta;
  - `power_frame_texture(info, mirror=False) -> np.ndarray`, com o mesmo tamanho de `frame_texture(info)`, (h*4)x(w*4)x4;
  - no pacote: `p_<silhueta>.bmp`, `p_<silhueta>.txt` (uma linha `"%.4f\n" % dy`) e `q_<preenchimento>.bmp`.

- [ ] **Passo 1: testes que falham**

```python
def test_power_place():
    for h, info in hm.SIL.items():
        assert abs(hm.power_place(info) - 54.0 / (4.375 * 64)) < 1e-4      # 0,1929 nas duas silhuetas

def test_power_frame_texture():
    for h, info in hm.SIL.items():
        right = info['side'] == 'right'
        fr, pf = hm.frame_texture(info, mirror=right), hm.power_frame_texture(info, mirror=right)
        assert pf.shape == fr.shape
        y_life = int(round((info['fill'][2] + info['fill'][3]) / 2 * 4))       # linha da vida na imagem 4x
        y_pow = y_life + int(round(hm.power_place(info) * info['h'] * 4))
        assert pf[y_life, :, 3].max() == 0                                     # nada na linha da vida
        row = pf[y_pow]
        op = np.nonzero(row[:, 3] > 128)[0]
        lr = np.nonzero(fr[y_life, :, 3] > 128)[0]
        outer_p, outer_l = (op[0], lr[0]) if right else (op[-1], lr[-1])
        assert abs(int(outer_p) - int(outer_l)) <= 8                           # ponta de fora alinhada com a da vida
        col = pf[:, (op[0] + op[-1]) // 2]
        inner = np.nonzero(np.abs(col[:, :3].astype(int) - _hex(hm.COL['empty'])).max(1) <= 12)[0]   # interior vazio (cor da vida)
        assert abs(len(inner) / 4 - hm.POWER_H * hm.BAR_H / 4.375) <= 2        # 3/4 da altura visível (em texels)
        fx0, fx1, _, _ = hm.fill_tex_rect(info)                                # começo da faixa do jogo (4x)
        stub = row[int(fx1) + 6] if right else row[int(fx0) - 6]               # logo antes da faixa, já sob a moldura
        assert stub[3] > 200 and stub[2] > stub[0] + 100                       # ponta azul
        assert not any(np.abs(row[:, :3].astype(int) - _hex(hm.COL['groove'])).max(1) <= 12)   # sem divisórias

```

E em `test_build_pack_files` (já existente), que conta as imagens gravadas, acrescentar ao fim do `with`:

```python
        for h in hm.SIL:
            assert 'p_%s.bmp' % h in names
            assert abs(float(open(os.path.join(out, 'p_%s.txt' % h)).read()) - hm.power_place(hm.SIL[h])) < 1e-4
        for h in hm.FILLS:
            assert 'q_%s.bmp' % h in names
```

e trocar a conta final por `assert n == len(hm.SIL) * 3 + len(hm.FILLS) * 2 + len(hm.MIRRORS)` (o `n` conta as imagens: moldura, `m_` e `p_` por silhueta; preenchimento e `q_` por preenchimento; relógios).

- [ ] **Passo 2: rodar e ver falhar**

Rodar: `cd tools/hd_menu && python3 -m pytest -q test_hud_medalhao.py -k "power_place or power_frame or build_pack_files"`
Esperado: FALHA com `AttributeError: ... power_place` e arquivos `p_` faltando.

- [ ] **Passo 3: implementar `power_place`, `power_frame_texture` e a gravação no pacote**

**`power_frame_texture`:**
- Reaproveita a cápsula de `frame_texture`, com o mesmo `U`, `uin` e `f1` (ponta de fora no mesmo lugar). Muda isto:
  - `ymid` passa a ser a linha da vida mais `POWER_DY_PX`;
  - `hh` passa a ser `POWER_H * BAR_H / 2 + 1`;
  - não tem divisórias;
  - o interior vazio usa a mesma cor `COL['empty']` da moldura da vida (a montagem usou azul-marinho; a cor da vida mantém as duas barras iguais);
  - fora da cápsula, alfa 0.
- A **ponta azul** pinta o interior de `uin` até o começo da faixa do jogo (`fx0` no Pernalonga; no Taz, o lado do medalhão, pela mesma convenção de `U`) com `POWER_L` e o mesmo brilho do preenchimento.

**`build_medalhao_pack`:** grava `p_`/`.txt` no laço das silhuetas e `q_` no laço de `FILLS`. A prévia (`preview`) mostra a barra do poder abaixo da vida.

- [ ] **Passo 4: rodar e ver passar**

Rodar: `cd tools/hd_menu && python3 -m pytest -q`
Esperado: todos passam.

- [ ] **Passo 5: conferir a prévia**

Rodar `build_medalhao_pack` numa pasta temporária, com os retratos sintéticos do teste, e abrir `medalhao_previa.png`.
Esperado: a moldura fina sai de trás do medalhão, tem a ponta azul, e a ponta de fora está alinhada com a vida, como em `segunda_barra_opcoes.png` (A1, opção b).

- [ ] **Passo 6: commit**

```bash
git add tools/hd_menu/hud_medalhao.py tools/hd_menu/test_hud_medalhao.py
git commit -m "HUD novo: moldura da barra do poder com ponta azul (gerador e pacote)"
```

### Task 3 (Tarefa 3): contas puras do poder (mod)

**Arquivos:**
- Modificar: `src/hud_math.h`, `src/hud_math.c`
- Teste: `tests/test_hud_math.c`

**Interfaces:**
- Produz:
  - `int hud_power_parse(const char *txt, float *dy)`: 1 se o texto tem um número com 0 < dy < 0,5;
  - `int hud_power_is(float yc, float y0, float ay, float cy, float dy)`: 1 se o centro `yc` de um preenchimento fica mais perto da linha do poder do que da linha da vida. Silhueta na tela com `Y(t) = y0 + ay*t`, t = 0 embaixo da imagem; a linha da vida fica em t = 1 − cy e a do poder em t = 1 − (cy + dy);
  - `int hud_power_visible(int w)`: 1 se a largura mostrada for maior que 0 (-1 e 0 escondem).

- [ ] **Passo 1: testes que falham**

Acrescentar em `tests/test_hud_math.c`, no estilo dos CHECK existentes. Os valores são `cy` = 0,5427 (linha da vida do Pernalonga: (31,13 + 38,33) / 2 / 64), `cy` = 0,5855 no Taz e `dy` = 0,1929:

```c
static void test_power_parse(void) {
    float dy = 0;
    CHECK(hud_power_parse("0.1929\n", &dy) && fabsf(dy - 0.1929f) < 1e-4f);
    CHECK(!hud_power_parse("", &dy) && !hud_power_parse("0", &dy) && !hud_power_parse("0.7", &dy) && !hud_power_parse("x", &dy));
}
static void test_power_is_without_life(void) {        // só o poder no quadro (vida piscando): ainda é poder
    float y0 = 1000, ay = -280, cy = 0.5427f, dy = 0.1929f;
    float y_life = y0 + ay * (1 - cy), y_pow = y0 + ay * (1 - cy - dy);
    CHECK(hud_power_is(y_pow, y0, ay, cy, dy) == 1);
    CHECK(hud_power_is(y_life, y0, ay, cy, dy) == 0);
    CHECK(hud_power_is(y_pow + 3, y0, ay, cy, dy) == 1);   // arredondamento de pixel
}
static void test_power_is_follows_silhouette(void) {  // HUD deslizando: tudo anda junto
    for (float off = -300; off <= 300; off += 75) {
        float y0 = 1000 + off, ay = -280, cy = 0.5427f, dy = 0.1929f;
        CHECK(hud_power_is(y0 + ay * (1 - cy - dy), y0, ay, cy, dy) == 1);
        CHECK(hud_power_is(y0 + ay * (1 - cy), y0, ay, cy, dy) == 0);
    }
}
static void test_power_is_flipped_axis(void) {        // eixo da tela para cima (ay > 0) e Taz (cy 0.5855)
    float y0 = -400, ay = 280, cy = 0.5855f, dy = 0.1929f;
    CHECK(hud_power_is(y0 + ay * (1 - cy - dy), y0, ay, cy, dy) == 1);
    CHECK(hud_power_is(y0 + ay * (1 - cy), y0, ay, cy, dy) == 0);
}
static void test_power_visible(void) {
    CHECK(!hud_power_visible(-1) && !hud_power_visible(0) && hud_power_visible(1) && hud_power_visible(80));
}
```

Chamar as cinco no `main` do teste.

- [ ] **Passo 2: rodar e ver falhar**

Rodar: `gcc -std=c11 -O2 -Wall -Wextra -o build/test_hud_math tests/test_hud_math.c src/hud_math.c -lm`
Esperado: erro de ligação, `undefined reference to hud_power_parse`.

- [ ] **Passo 3: implementar as três funções em `src/hud_math.c` e declarar em `src/hud_math.h`**

Cada uma com um comentário de uma linha no `.h`, no estilo dos que já existem.

- [ ] **Passo 4: rodar e ver passar**

Rodar: `gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_hud_math tests/test_hud_math.c src/hud_math.c -lm && build/test_hud_math`
Esperado: todas as verificações ok, nenhuma `FALHOU`.

- [ ] **Passo 5: commit**

```bash
git add src/hud_math.h src/hud_math.c tests/test_hud_math.c
git commit -m "HUD novo: contas do poder (linha, reconhecimento e visibilidade)"
```

### Task 4 (Tarefa 4): moldura e preenchimento do poder no jogo (mod)

**Arquivos:**
- Modificar: `src/glnames.h`, com a faixa `GLN_POWER_BASE 0x7B1B0134u` e `GLN_POWER_N 4u` (2 molduras + 2 preenchimentos), sem cruzar as outras faixas.
- Modificar: `src/bbfix.c`, perto de `medal_load`/`medal_draw`/`h_End`.
- Teste: `tests/test_toon.c`, que já confere que as faixas de `glnames.h` não se sobrepõem; só rodar.

**Interfaces:**
- Consome: `hud_power_parse`, `hud_power_is`, `hud_power_visible` (Tarefa 3) e os arquivos `p_`/`q_` (Tarefa 2).
- Produz (internas de `bbfix.c`):
  - `typedef struct { GLuint frame, fill_game, fill_tex; float dy; int ok; } POWER;` e `static POWER g_power[2];`, com o índice igual a `medal_slot`;
  - `static int power_load(unsigned long long hs_sil);`
  - `static void power_fill_seen(unsigned long long hs_fill, GLuint name);`
  - `static void power_draw(void);`

- [ ] **Passo 1: carregar as peças**

**`power_load(hs_sil)`:**
- Chamado logo depois de `medal_load` dar certo.
- Lê `p_<hash>.txt` (`hud_power_parse`) e `p_<hash>.bmp`, que deve ter o mesmo tamanho da moldura nova da silhueta. Sobe a imagem com `tex_upload_mip` em `GLN_POWER_BASE + slot` e guarda a sombra com `sh_store`.
- Se um arquivo faltar, `ok = 0` e o log registra uma vez: `"HUD novo: %s faltando (sem moldura do poder; a barra do poder fica como antes)"`.

**`power_fill_seen(hs_fill, name)`:**
- Chamado onde o mod já calcula o `hs` das texturas do HUD, para os dois hashes de preenchimento.
- Guarda o nome do jogo daquele preenchimento e sobe `q_<hash>.bmp` em `GLN_POWER_BASE + 2 + slot`.
- O slot do preenchimento é 0 para `16463c6abc682e5c` e 1 para `6da516a4789678d7`.

**Contexto apagado e textura do jogo apagada:** limpar como `medal_reset`/`medal_forget`.

- [ ] **Passo 2: desenhar a moldura no `h_End` da silhueta**

**`power_draw()`:**
- No `h_End`, quando `sh_do & SH_DO_MEDAL`, chamar **antes** de `medal_draw()`.
- Para cada quad da silhueta (como em `medal_draw`):
  - desenhar a textura `frame` nos mesmos quatro cantos do quad já alargado, com o s/t da imagem inteira (0..1);
  - usar a mesma cor `r.c`, o mesmo estado GL e a mesma sombra (`hud_on_quad`) do medalhão.
- Só desenha se `g_power[slot].ok` e `hud_power_visible(*(volatile short *)(slot ? 0x4cf1ea : 0x4cf1da))`.
- Guarda o `SH_RECT` da silhueta do quadro em `g_power[slot]`, para o passo 3.
  - Até 4 por personagem por quadro.
  - Zerados em `mn_new_pass`/início do quadro.
  - O passo 3 usa o mais próximo em y.

- [ ] **Passo 3: trocar a textura do preenchimento do poder**

No `h_End`, com `SH_DO_FILL`, depois de `fill_crop()` e antes de `sh_replay`:
- se `sh_tex` for o `fill_game` de um slot com `ok`;
- e `hud_power_is` der 1, usando o centro y do quad, a silhueta do mesmo slot neste quadro (`y0`, `ay` do `SH_RECT`), `cy` = `g_medal[slot].m[1]` e `dy`;
- então: `r_BindTexture(GL_TEXTURE_2D, fill_tex)`, depois `sh_replay`, depois `r_BindTexture(GL_TEXTURE_2D, sh_tex)`.

Sem silhueta no quadro, não troca nada.

- [ ] **Passo 4: compilar e rodar todos os testes**

Rodar: `./build.sh > /tmp/b.log 2>&1; echo rc=$?; grep -a -E "warning|error|FALHOU" /tmp/b.log`
Esperado: `rc=0`, nenhuma linha de aviso, erro ou FALHOU, e `test_toon` ok (faixas de nomes sem sobreposição).

- [ ] **Passo 5: conferir o log sem as peças novas**

Raciocinar sobre o código, ou rodar `power_load` num teste rápido com a pasta sem `p_`. Esperado: uma linha `"... faltando (sem moldura do poder ...)"` e nenhum outro efeito: nada é desenhado e nenhuma textura é trocada.

- [ ] **Passo 6: commit**

```bash
git add src/glnames.h src/bbfix.c
git commit -m "HUD novo: moldura e preenchimento azul da barra do poder no jogo"
```

### Task 5 (Tarefa 5): no jogo, notas e documentação

**Arquivos:**
- Modificar: `CHANGELOG.md` (seção `## 0.15.1`, entrada da barra do poder), `README.md` (parágrafo do HUD novo: barra do poder; regerar o pacote) e `tools/hd_menu/README.md` (arquivos `p_`/`q_`).

**Pré-requisito:** a correção do piscar já está neste ramo.

- [ ] **Passo 1: regerar o pacote no PC do Night**

Pelo `gerar.bat`/`make_pack.py` de sempre, com o jogo fechado. Conferir que existem `p_6153c0570df99ae9.bmp/.txt`, `p_3ff28889dc2f9625.bmp/.txt`, `q_16463c6abc682e5c.bmp` e `q_6da516a4789678d7.bmp` em `bin\hd\hud\medalhao`.

- [ ] **Passo 2: instalar a DLL (jogo fechado) e testar com o Night**

Em VICA01, conferir:
- poder ativo: moldura fina com ponta azul, preenchimento azul cortado e sem divisões;
- poder acabando: a moldura some quando a barra zera;
- HUD entrando e saindo;
- pausa;
- dano com o poder ativo (moldura parada, sem bloco);
- Pernalonga e Taz na tela;
- `style=0` igual a hoje;
- uma fase sem poder igual a hoje.

Uma captura (F12) do poder ativo vai para conferência.

- [ ] **Passo 3: documentação e commit**

```bash
git add CHANGELOG.md README.md tools/hd_menu/README.md
git commit -m "0.15.1: barra do poder com moldura (notas e documentação)"
```
